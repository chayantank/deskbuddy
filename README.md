# DeskBuddy — Open Source ESP32-C3 Desk Companion (v1.2.0)

DeskBuddy is a fully open-source, ultra-fluid customizable firmware for the ESP32-C3 Super Mini paired with a 0.96" SSD1306 OLED display and a TTP223 capacitive touch sensor. It serves as a dynamic, interactive desktop companion competing with commercial companions (Vector/Emo/Desktop Buddy), featuring 19 procedurally animated expressions, eye style customizations (Classic Oval, Vector Square, Emo Neon, Cyber Dot), a captive portal for easy WiFi setup with city geocoding, screen-wide jumbo clock faces, live weather data, India-specific world APIs (24K Gold Price, India Sports, Headlines, Crypto), and touch mini-games.

This project was built as a zero-latency, open-source alternative to closed-source desktop companions, providing superior animation fluidity, a robust UI, and zero reliance on paid API keys.

---

## ✨ What's New in v1.2.0

- 🤖 **Competition-Grade Pet Expressions & Custom Eye Styles**:
  - 19 procedurally animated expressions including `PARTY`, `CHILL`, `LOVE`, `ANNOYED`, `SKEPTICAL`, and `SURPRISED`.
  - **4 Selectable Eye Styles**: `Classic Oval`, `Vector Square` (Anki Vector style), `Neon Outline` (Emo style), and `Cyber Dot` (Matrix style), switchable live in Settings.
  - Micro-animations: Soft breathing idle pulsation and dynamic eyebrow physics.
- 🕒 **Screen-Wide Jumbo Digital Clock Mode**:
  - Full-width jumbo time display using `ClockFont24pt7b` font with animated blinking colon, live day/date header, and smooth seconds progress track.
  - NVS storage persistence for preferred clock face.
  - **Pomodoro Timer (25 min)** & 7 timer presets (1m, 3m, 5m, 10m, 15m, 25m, 60m).
- 📰 **India-Specific & Global Live Data Feeds**:
  - **24K Gold Price**: Live rate in **₹/10g** (INR) & **$/oz** (USD).
  - **India Sports News**: Live Cricket & Sports headlines with smooth marquee scrolling.
  - **India National News**: Top headlines from India.
  - **Tech News**: Technology stories.
  - **Crypto Live Rates**: Bitcoin (BTC) & Ethereum (ETH) prices.
  - **Quotes & Facts**: Inspirational quotes & random facts.
- 📍 **City Location Geocoding**: Enter any city name in the WiFi setup portal (e.g. *Delhi, Mumbai, Bangalore, London, NYC, Tokyo*) to automatically geocode weather coordinates.

---

## Features

- **Procedural Face Engine:** 19 fluidly animated expressions. No bitmap bloat, resulting in tiny flash footprint and smooth 30+ FPS animation.
- **Single-Touch Navigation:** Full menu and OS navigation using a single TTP223 capacitive touch sensor (tap, hold-and-let-go, with a corner icon that shows what letting go will do).
- **Captive Portal Setup:** Broadcasts `DeskBuddy-Setup` AP on first boot for browser configuration of WiFi credentials and city location.
- **5 Clock Modes:** Screen-Wide Digital, Analog Watch, Binary BCD, Millisecond Stopwatch, and Countdown/Pomodoro Timer.
- **Live Weather:** Free integration with Open-Meteo for current conditions and 3-day forecasting.
- **India Info App:** 9 pages (gold, markets, market mood, five news feeds, quote) from the Pi feed service.
- **4 Mini-Games:** Dino Runner, Flappy, Stack, and Reaction Time with NVS flash high scores.
- **Persistent Settings:** Adjust brightness, 12/24h format, screen flipping, eye styles, and sleep timeouts.

---

## Hardware BOM

1. **ESP32-C3 Super Mini:** (Or equivalent ESP32-C3 board)
2. **0.96" I2C OLED Display:** SSD1306 (128x64 resolution, 0x3C address)
3. **TTP223 Capacitive Touch Sensor:** Single digital pin touch input
4. **Enclosure:** Any 3D printed desktop robot case

### Wiring

| ESP32-C3 Pin | Component Pin | Function |
|---|---|---|
| 3.3V | VCC (OLED & Touch) | 3.3V Power |
| GND | GND (OLED & Touch) | Ground |
| GPIO 8 | SDA (OLED) | I2C Data |
| GPIO 9 | SCL (OLED) | I2C Clock |
| GPIO 7 | SIG/OUT (Touch) | Digital Input |

---

## Building & Flashing

This project is built using **PlatformIO**.

1. Clone this repository:
   ```bash
   git clone https://github.com/chayantank/deskbuddy.git
   cd deskbuddy
   ```
2. Open in VS Code with PlatformIO extension installed.
3. Build & Upload:
   ```bash
   pio run -t upload
   ```

### Settings from your phone

Once the buddy is on Wi-Fi, open **http://deskbuddy.local** (or its IP, shown in Settings > IP) on a phone
on the same network. Brightness, 12/24 h, screen flip, auto tabs, eye style, sleep time, Pomodoro lengths and
up to 4 weather cities (type a name, pick the match) apply right away and are saved on the device. The
"Show" button puts any expression on the buddy. Resets stay on the device's own menu. The page has no
login: anyone on your Wi-Fi can change these settings.

### Updates over Wi-Fi

After the first USB flash, updates can go over Wi-Fi. Add to `include/local_config.h` (git-ignored):

```c
#define OTA_PASSWORD  "pick-a-password"
#define OTA_DEVICE_IP "192.168.x.x"      // the buddy's IP
#define OTA_RELAY     "user@host"        // optional: ssh host on the buddy's LAN, if your computer isn't
```

Then run `./tools/ota.sh`. The screen shows a progress bar and the buddy restarts; settings and Wi-Fi are kept.
Without `OTA_PASSWORD` set, Wi-Fi updates stay off. Moving from the older single-slot layout needs one USB flash
(`pio run -t upload` writes the new partition table).

---

## India Info Feed (runs on a Raspberry Pi / any always-on Linux box)

The Info app shows real Indian data gathered by `server/feed.py` (Python 3, standard library only) and served as one small JSON on your LAN:

- **Gold:** IBJA benchmark rates (24K, 22K, silver), Rs per 10 g excl. 3% GST, change vs the previous trading day
- **Markets:** Nifty 50, Sensex, Bank Nifty, India VIX, USD/INR, open/closed, day trend and breadth (Moneycontrol)
- **News:** The Hindu (India), Times of India (top, sports), Economic Times (markets), Gadgets360 (tech)
- **Quote:** a well-attributed Indian quote, changing every hour

It also serves `GET /weather?lat=..&lon=..` (Open-Meteo forecast plus India's CPCB AQI from 24-hour PM2.5/PM10) and `GET /server` (a ~200-byte summary of a Pironman/Pi monitor API on `localhost:34001`), so the device makes small plain-HTTP requests on the LAN instead of slow TLS calls.

Run it with `python3 server/feed.py --port 8450` (or as a systemd service), then set `#define FEED_BASE "http://<pi-ip>:8450"` in `include/local_config.h`. Markets refresh every minute during trading hours, gold every 30 min, news every 10 min.

## Usage & Touch Gestures

One touch pad. Everything happens when you **let go**, and a small icon in the top-right corner always shows what letting go will do:

| Let go after | Corner icon | What happens |
|---|---|---|
| under 0.5 s | (none) | **Tap:** next item, or the screen's main action |
| 0.5 – 1.5 s | ✓ in a filled circle | **Select:** open / start / change |
| 1.5 – 4 s | ← in a filled circle | **Back** one level: game → games list → menu → face |
| over 4 s | ✕ in an empty circle | Cancel: nothing happens |

A ring fills before the first icon appears. Screens with nothing to select (clock faces, Server) skip the ✓. Hints on screen use the same mini icons, e.g. "✓ start  tap next".

- **Face:** tap pets it (tap fast for hearts). Let go at ✓ to open the menu. Keep resting your finger and the icon becomes a heart: a long pet, its eyes melt happily.
- **Menu:** tap = next app, ✓ = open it, ← = back to the face. Left alone for 10 s it returns to the screen you opened it from.
- **Clock:** tap = next mode (the name flashes): Digital, Analog, Binary, Stopwatch, Timer, Pomodoro. Stopwatch: ✓ = start / stop / reset. Timer: tap picks 1, 5, 10, 25 or 60 min, ✓ = start / pause / reset. Pomodoro: 4 rounds of 25 min focus + 5 min break (15 min after the 4th), ✓ = start / pause; it counts today's sessions. All of them keep running on other screens; when one ends the clock opens and the screen flashes until you touch it.
- **Weather:** temperature, feels-like, humidity, wind, India AQI (CPCB scale, highlighted when Poor or worse); tap = 3-day forecast with rain chance, ✓ = refresh.
- **Info:** tap = next page, ✓ = refresh. **Server:** live CPU / RAM / temperature / fan / network / uptime; tap = storage page (disk usage bars).
- **Games:** on the list, tap = next game, ✓ = play. While playing, a touch counts the moment your finger lands; hold to ← to leave.
- **Settings:** tap = next row, ✓ = change it. Reset WiFi and Factory Rst ask "Sure?" first.

---

## License

Distributed under the MIT License. See [LICENSE](LICENSE) for details.
