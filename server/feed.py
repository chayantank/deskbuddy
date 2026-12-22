#!/usr/bin/env python3
"""DeskBuddy feed: real India-specific data, gathered on the Pi and served as one small JSON.

Sources (checked working from the Pi, 2026-12-22):
  gold    IBJA benchmark rates (ibjarates.com), Rs per 10 g / per kg, excluding GST
  markets Moneycontrol price API: Nifty 50, Sensex, Bank Nifty, India VIX, USD/INR
  news    RSS: The Hindu (national), Times of India (top), Economic Times (markets),
          Times of India (sports), Gadgets360 (tech)
  quote   curated list of well-attributed Indian quotes, rotating hourly

  weather Open-Meteo forecast + air quality for the device's lat/lon; AQI on India's CPCB scale
  server  the Pi's own monitor API (localhost:34001), cut down to what the screen shows

GET /feed returns gold, markets, news, quote; GET /weather?lat=..&lon=.. and GET /server are
small extras. Text is plain ASCII so the OLED font can draw it.
Run: python3 feed.py [--port 8450]   |   python3 feed.py --once  (fetch once, print, exit)
"""
import html
import json
import re
import sys
import threading
import time
import unicodedata
import urllib.request
import xml.etree.ElementTree as ET
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

UA = "Mozilla/5.0 (X11; Linux aarch64) AppleWebKit/537.36 Chrome/120 Safari/537.36"
MC = "https://priceapi.moneycontrol.com/pricefeed/notapplicable/"
INDICES = {"nifty": "inidicesindia/in%3BNSX", "sensex": "inidicesindia/in%3BSEN",
           "banknifty": "inidicesindia/in%3Bnbx", "vix": "inidicesindia/in%3BIDXN"}
USDINR = "currencyspot/%24%24%3BUSDINR"
FEEDS = {
    "india":    "https://www.thehindu.com/news/national/feeder/default.rss",
    "top":      "https://timesofindia.indiatimes.com/rssfeedstopstories.cms",
    "business": "https://economictimes.indiatimes.com/markets/rssfeeds/1977021501.cms",
    "sports":   "https://timesofindia.indiatimes.com/rssfeeds/4719148.cms",
    "tech":     "https://feeds.feedburner.com/gadgets360-latest",
}
QUOTES = [
    ("Where the mind is without fear and the head is held high.", "Rabindranath Tagore"),
    ("Faith is the bird that feels the light when the dawn is still dark.", "Rabindranath Tagore"),
    ("You can't cross the sea merely by standing and staring at the water.", "Rabindranath Tagore"),
    ("Arise, awake, and stop not till the goal is reached.", "Swami Vivekananda"),
    ("Strength is life, weakness is death.", "Swami Vivekananda"),
    ("The weak can never forgive. Forgiveness is the attribute of the strong.", "Mahatma Gandhi"),
    ("Freedom is not worth having if it does not include the freedom to make mistakes.", "Mahatma Gandhi"),
    ("If you want to shine like a sun, first burn like a sun.", "A.P.J. Abdul Kalam"),
    ("Dream, dream, dream. Dreams transform into thoughts and thoughts result in action.", "A.P.J. Abdul Kalam"),
    ("Excellence is a continuous process and not an accident.", "A.P.J. Abdul Kalam"),
    ("Educate, agitate, organise.", "B.R. Ambedkar"),
    ("Democracy is not merely a form of government. It is primarily a mode of associated living.", "B.R. Ambedkar"),
    ("Swaraj is my birthright and I shall have it.", "Bal Gangadhar Tilak"),
    ("Give me blood, and I will give you freedom.", "Subhas Chandra Bose"),
    ("You have the right to your work, but never to the fruits of work.", "Bhagavad Gita 2.47"),
    ("Truth alone triumphs. (Satyameva Jayate)", "Mundaka Upanishad"),
    ("The world is one family. (Vasudhaiva Kutumbakam)", "Maha Upanishad"),
    ("I don't believe in taking right decisions. I take decisions and then make them right.", "Ratan Tata"),
]

_cache = {"gold": None, "markets": None, "news": {}, "updated": {}}
_lock = threading.Lock()


def ascii_text(s):
    """Plain ASCII for the OLED font: smart quotes/dashes mapped, Rs for the rupee sign, rest dropped."""
    s = html.unescape(s or "")
    for a, b in (("\u20b9", "Rs "), ("\u2018", "'"), ("\u2019", "'"), ("\u201c", '"'), ("\u201d", '"'),
                 ("\u2013", "-"), ("\u2014", "-"), ("\u2026", "..."), ("\xa0", " ")):
        s = s.replace(a, b)
    s = unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode()
    return re.sub(r"\s+", " ", s).strip()


def get(url, timeout=12):
    req = urllib.request.Request(url, headers={"User-Agent": UA, "Accept": "*/*"})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return r.read().decode("utf-8", "replace")


def parse_ibja(page):
    """Today's IBJA rates (PM if published, else AM) and the previous trading day's 24K rate."""
    text = re.sub(r"<script.*?</script>|<style.*?</style>", " ", page, flags=re.S)
    text = re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", " ", text)))

    def am_pm(label):
        m = re.search(label + r" (\d{4,7}) (\d{0,7})", text)
        if not m:
            return None, None
        am, pm = int(m.group(1)), int(m.group(2) or 0)
        return (pm, "PM") if pm > 0 else (am, "AM")

    g24, session = am_pm(r"Gold 999")
    g22, _ = am_pm(r"Gold 916")
    silver, _ = am_pm(r"Silver 999")
    rows = re.findall(r"(\d\d/\d\d/\d{4}) (\d{5,7}) \d{5,7} (\d{5,7}) \d{4,7} \d{4,7} (\d{5,7})",
                      text[text.find("Previous"):])
    prev = rows[0] if rows else None
    if not g24:
        # Before today's AM table is out the page shows only the last rate per gram; that rate
        # belongs to the newest row's day, so compare it with the day before (rows[1]).
        m = re.search(r"999 Purity (\d{4,6}) \(1 Gram\)", text)
        m22 = re.search(r"916 Purity (\d{4,6}) \(1 Gram\)", text)
        if not m:
            raise ValueError("IBJA: 24K rate not found")
        g24, session = int(m.group(1)) * 10, "LAST"
        g22 = int(m22.group(1)) * 10 if m22 else None
        silver = int(rows[0][3]) if rows else None
        prev = rows[1] if len(rows) > 1 else None
    out = {"g24": g24, "g22": g22, "silver_kg": silver, "session": session,
           "g24_gst": round(g24 * 1.03), "unit": "Rs/10g, excl. 3% GST"}
    if prev:
        p24 = int(prev[1])
        out.update(prev_date=prev[0], prev_g24=p24, chg=g24 - p24, pct=round((g24 - p24) * 100 / p24, 2))
    return out


def fetch_gold():
    return parse_ibja(get("https://ibjarates.com/"))


def fetch_markets():
    out = {}
    for key, path in INDICES.items():
        d = json.loads(get(MC + path))["data"]
        out[key] = {"v": float(d["pricecurrent"]), "chg": float(d["CHANGE"]), "pct": float(d["PERCCHANGE"]),
                    "week_pct": float(d.get("cl1wPerChange") or 0)}
        if key == "nifty":
            out["state"] = d.get("market_state", "")
            out["adv"], out["dec"] = int(d.get("adv") or 0), int(d.get("decl") or 0)
            out["asof"] = d.get("lastupd", "")
    d = json.loads(get(MC + USDINR))["data"]
    out["usdinr"] = {"v": float(d["pricecurrent"]), "chg": float(d["CHANGE"]), "pct": float(d["PERCCHANGE"])}
    out["trend"] = trend(out["nifty"]["pct"], out["adv"], out["dec"])
    return out


def trend(pct, adv, dec):
    """Day trend from Nifty's move and breadth (Nifty 50 stocks up vs down)."""
    if pct >= 0.3 and adv > dec:
        return "Bullish"
    if pct <= -0.3 and dec > adv:
        return "Bearish"
    return "Sideways"


def fetch_news(url, n=6):
    root = ET.fromstring(get(url).encode("utf-8"))
    titles = [ascii_text(i.findtext("title")) for i in root.iter("item")]
    return [t for t in titles if t][:n]


def refresh(name):
    try:
        if name == "gold":
            val = fetch_gold()
        elif name == "markets":
            val = fetch_markets()
        else:
            val = fetch_news(FEEDS[name])
        with _lock:
            if name in FEEDS:
                _cache["news"][name] = val
            else:
                _cache[name] = val
            _cache["updated"][name] = int(time.time())
    except Exception as e:   # keep the last good value; report the failure
        print(f"{datetime.now():%H:%M:%S} {name} failed: {e}", file=sys.stderr, flush=True)


# India's National AQI (CPCB): sub-index breakpoints for 24-h PM2.5 and PM10 (ug/m3)
AQI_BANDS = [(0, 50, "Good"), (51, 100, "Satisfactory"), (101, 200, "Moderate"),
             (201, 300, "Poor"), (301, 400, "Very Poor"), (401, 500, "Severe")]
PM25_BP = [(0, 30), (31, 60), (61, 90), (91, 120), (121, 250), (251, 500)]
PM10_BP = [(0, 50), (51, 100), (101, 250), (251, 350), (351, 430), (431, 1000)]


def sub_index(c, bps):
    for (clo, chi), (ilo, ihi, _) in zip(bps, AQI_BANDS):
        if c <= chi:
            return round(ilo + (ihi - ilo) * (max(c, clo) - clo) / (chi - clo))
    return 500


def india_aqi(pm25, pm10):
    aqi = max(sub_index(pm25, PM25_BP), sub_index(pm10, PM10_BP))
    return aqi, next(name for lo, hi, name in AQI_BANDS if aqi <= hi)


_weather = {}   # (lat, lon) -> (fetched_at, data)


def fetch_weather(lat, lon):
    key = (round(lat, 2), round(lon, 2))
    hit = _weather.get(key)
    if hit and time.time() - hit[0] < 600:
        return hit[1]
    q = f"latitude={lat:.4f}&longitude={lon:.4f}&timezone=auto"
    w = json.loads(get("https://api.open-meteo.com/v1/forecast?" + q +
                       "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m"
                       "&daily=temperature_2m_max,temperature_2m_min,weather_code,precipitation_probability_max"
                       "&forecast_days=3"))
    c, d = w["current"], w["daily"]
    data = {"t": round(c["temperature_2m"]), "feels": round(c["apparent_temperature"]),
            "hum": c["relative_humidity_2m"], "code": c["weather_code"], "wind": round(c["wind_speed_10m"]),
            "days": [{"day": "Today" if i == 0 else datetime.strptime(d["time"][i], "%Y-%m-%d").strftime("%a"),
                      "lo": round(d["temperature_2m_min"][i]), "hi": round(d["temperature_2m_max"][i]),
                      "code": d["weather_code"][i], "rain": d["precipitation_probability_max"][i] or 0}
                     for i in range(3)]}
    try:   # 24-h mean PM, as the Indian AQI is defined
        a = json.loads(get("https://air-quality-api.open-meteo.com/v1/air-quality?" + q +
                           "&hourly=pm2_5,pm10&past_days=1&forecast_days=1"))["hourly"]
        now = datetime.now().strftime("%Y-%m-%dT%H:00")
        n = a["time"].index(now) + 1 if now in a["time"] else len(a["time"])
        pm25 = [v for v in a["pm2_5"][max(0, n - 24):n] if v is not None]
        pm10 = [v for v in a["pm10"][max(0, n - 24):n] if v is not None]
        data["aqi"], data["aqi_cat"] = india_aqi(sum(pm25) / len(pm25), sum(pm10) / len(pm10))
        data["pm25"] = round(pm25[-1])
    except Exception as e:
        print(f"{datetime.now():%H:%M:%S} air quality failed: {e}", file=sys.stderr, flush=True)
    _weather[key] = (time.time(), data)
    return data


def fetch_server():
    """The Pi monitor's report cut to what the screen shows (its full report is several KB)."""
    d = json.loads(get("http://localhost:34001/api/v1.0/get-history?n=1", timeout=3))["data"]
    if isinstance(d, list):
        d = d[0]
    names = {"nvme0n1": "NVMe", "mmcblk0": "SD", "sda": "sda", "sdb": "sdb", "sdc": "sdc", "sdd": "sdd"}
    disks = [{"name": names.get(k[10:-8], k[10:-8]), "pct": round(v)} for k, v in d.items()
             if k.startswith("disk_/dev/") and k.endswith("_percent") and v is not None]
    return {"cpu": round(d.get("cpu_percent") or 0), "temp": round(d.get("cpu_temperature") or 0, 1),
            "ram": round(d.get("memory_percent") or 0), "fan": d.get("pwm_fan_speed") or 0,
            "dn": d.get("network_download_speed") or 0, "up": d.get("network_upload_speed") or 0,
            "uptime_h": int((time.time() - (d.get("boot_time") or time.time())) // 3600), "disks": disks}


def market_hours(now=None):
    now = now or datetime.now()   # the Pi runs on IST
    return now.weekday() < 5 and (9, 0) <= (now.hour, now.minute) <= (15, 45)


def loop():
    last = {}
    while True:
        now = time.time()
        every = {"markets": 60 if market_hours() else 900, "gold": 1800}
        every.update({k: 600 for k in FEEDS})
        for name, sec in every.items():
            if now - last.get(name, 0) >= sec:
                refresh(name)
                last[name] = now
        time.sleep(10)


def snapshot():
    with _lock:
        q = QUOTES[int(time.time() // 3600) % len(QUOTES)]
        return {"gold": _cache["gold"], "markets": _cache["markets"], "news": dict(_cache["news"]),
                "quote": {"text": q[0], "by": q[1]}, "updated": dict(_cache["updated"]), "now": int(time.time())}


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        path, _, query = self.path.partition("?")
        try:
            if path == "/feed":
                data = snapshot()
            elif path == "/weather":
                args = dict(p.split("=", 1) for p in query.split("&") if "=" in p)
                data = fetch_weather(float(args["lat"]), float(args["lon"]))
            elif path == "/server":
                data = fetch_server()
            else:
                self.send_error(404)
                return
        except (KeyError, ValueError):
            self.send_error(400, "need lat and lon")
            return
        except Exception as e:
            self.send_error(502, str(e)[:100])
            return
        body = json.dumps(data, separators=(",", ":")).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *a):
        pass


def self_check():
    assert ascii_text("\u20b91,24,890 \u2013 \u2018Nifty\u2019") == "Rs 1,24,890 - 'Nifty'"
    assert trend(0.5, 40, 10) == "Bullish" and trend(-0.65, 9, 41) == "Bearish" and trend(0.1, 30, 20) == "Sideways"
    sample = ("<td>Purity AM PM</td> Gold 999 125085 124890 Gold 995 124584 124390 Gold 916 114578 114399 "
              "Silver 999 148588 148050 Previous 30 Days AM PM 18/12/2026 125615 125112 115063 94211 73485 148065")
    g = parse_ibja(sample)
    assert (g["g24"], g["g22"], g["session"], g["prev_g24"], g["chg"]) == (124890, 114399, "PM", 125615, -725), g
    assert parse_ibja("Gold 999 125085 Gold 916 114578")["session"] == "AM"   # before the PM rate is out
    early = ("999 Purity 12489 (1 Gram) 916 Purity 11440 (1 Gram) Purity AM PM Rates will be uploaded soon NA "
             "Previous 30 Days AM PM 999 995 916 21/12/2026 125085 124584 114578 93814 73175 148588 48175 "
             "18/12/2026 125615 125112 115063 94211 73485 148065 49250")
    g = parse_ibja(early)   # before today's AM rate is out
    assert (g["g24"], g["g22"], g["session"], g["silver_kg"], g["prev_g24"]) == (124890, 114400, "LAST", 148588, 125615), g
    assert market_hours(datetime(2026, 12, 21, 10, 0)) and not market_hours(datetime(2026, 12, 20, 10, 0))
    # PM2.5 75 sits in 61-90 -> 101-200: 101 + 99 * 14/29 = 149
    assert india_aqi(25, 40) == (42, "Good") and india_aqi(75, 120) == (149, "Moderate")
    assert india_aqi(180, 300) == (346, "Very Poor") and india_aqi(600, 900)[1] == "Severe"


if __name__ == "__main__":
    self_check()
    if "--once" in sys.argv:
        for name in ["gold", "markets", *FEEDS]:
            refresh(name)
        print(json.dumps(snapshot(), indent=1))
        sys.exit(0)
    port = int(sys.argv[sys.argv.index("--port") + 1]) if "--port" in sys.argv else 8450
    threading.Thread(target=loop, daemon=True).start()
    ThreadingHTTPServer(("0.0.0.0", port), Handler).serve_forever()
