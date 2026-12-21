#!/usr/bin/env python3
"""DeskBuddy feed: real India-specific data, gathered on the Pi and served as one small JSON.

Sources (checked working from the Pi, 2026-12-22):
  gold    IBJA benchmark rates (ibjarates.com), Rs per 10 g / per kg, excluding GST
  markets Moneycontrol price API: Nifty 50, Sensex, Bank Nifty, India VIX, USD/INR
  news    RSS: The Hindu (national), Times of India (top), Economic Times (markets),
          Times of India (sports), Gadgets360 (tech)
  quote   curated list of well-attributed Indian quotes, rotating hourly

GET /feed returns everything; text is plain ASCII so the OLED font can draw it.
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
    if not g24:
        raise ValueError("IBJA: 24K rate not found")
    prev = re.search(r"(\d\d/\d\d/\d{4}) (\d{5,7}) \d{5,7} (\d{5,7})", text[text.find("Previous"):])
    out = {"g24": g24, "g22": g22, "silver_kg": silver, "session": session,
           "g24_gst": round(g24 * 1.03), "unit": "Rs/10g, excl. 3% GST"}
    if prev:
        p24 = int(prev.group(2))
        out.update(prev_date=prev.group(1), prev_g24=p24, chg=g24 - p24, pct=round((g24 - p24) * 100 / p24, 2))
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
        if self.path.split("?")[0] != "/feed":
            self.send_error(404)
            return
        body = json.dumps(snapshot(), separators=(",", ":")).encode()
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
              "Silver 999 148588 148050 Previous 30 Days AM PM 18/12/2026 125615 125112 115063 94211")
    g = parse_ibja(sample)
    assert (g["g24"], g["g22"], g["session"], g["prev_g24"], g["chg"]) == (124890, 114399, "PM", 125615, -725), g
    assert parse_ibja("Gold 999 125085 Gold 916 114578")["session"] == "AM"   # before the PM rate is out
    assert market_hours(datetime(2026, 12, 21, 10, 0)) and not market_hours(datetime(2026, 12, 20, 10, 0))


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
