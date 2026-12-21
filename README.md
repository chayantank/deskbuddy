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
- **Single-Touch Navigation:** Full menu and OS navigation using a single TTP223 capacitive touch sensor (Tap, Double-Tap, Long-Press).
- **Captive Portal Setup:** Broadcasts `DeskBuddy-Setup` AP on first boot for browser configuration of WiFi credentials and city location.
- **5 Clock Modes:** Screen-Wide Digital, Analog Watch, Binary BCD, Millisecond Stopwatch, and Countdown/Pomodoro Timer.
- **Live Weather:** Free integration with Open-Meteo for current conditions and 3-day forecasting.
- **World Info App:** 7 interactive categories with horizontal auto-scrolling news headlines and page indicators.
- **4 Mini-Games:** Dino Runner, Pong, Simon Says, and Reaction Time with NVS flash high scores.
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

---

## India Info Feed (runs on a Raspberry Pi / any always-on Linux box)

The Info app shows real Indian data gathered by `server/feed.py` (Python 3, standard library only) and served as one small JSON on your LAN:

- **Gold:** IBJA benchmark rates (24K, 22K, silver), Rs per 10 g excl. 3% GST, change vs the previous trading day
- **Markets:** Nifty 50, Sensex, Bank Nifty, India VIX, USD/INR, open/closed, day trend and breadth (Moneycontrol)
- **News:** The Hindu (India), Times of India (top, sports), Economic Times (markets), Gadgets360 (tech)
- **Quote:** a well-attributed Indian quote, changing every hour

Run it with `python3 server/feed.py --port 8450` (or as a systemd service), then set `#define FEED_URL "http://<pi-ip>:8450/feed"` in `include/local_config.h`. Markets refresh every minute during trading hours, gold every 30 min, news every 10 min.

## Usage & Touch Gestures

One touch pad, three gestures. They mean the same thing on every screen:

| Gesture | What it does |
|---|---|
| **Tap** | Next item / the screen's main action (instant, no double-tap wait) |
| **Hold until the check, then let go** | Open / select / start (the check appears after 0.5 s; you have until 2 s to let go) |
| **Keep holding 2 s** | Back one level: app → menu. In a game: exit the game |

While you hold, a small ring in the top-right corner fills for half a second and turns into a check mark: letting go now opens or selects.

- **Face:** tap pets it (tap fast for hearts). Hold to the check and let go to open the menu. Rest your finger 2 s or more and its eyes melt happily (a long pet, no menu).
- **Menu:** tap = next app, hold and let go = open it (any length of hold opens it). It returns to the face by itself after 10 s.
- **Clock / Weather / Info / Server:** tap = next mode or view, hold and let go = that screen's action (start/stop, refresh), keep holding 2 s = back to the menu.
- **Games:** on the list, tap = next game, hold and let go = play. In a game, the touch counts the moment your finger lands; keep holding 2 s to leave.
- **Settings:** tap = next row, hold and let go = change it. Wi-Fi reset and factory reset ask twice.

---

## License

Distributed under the MIT License. See [LICENSE](LICENSE) for details.
