# DeskBuddy

A small desk pet for the ESP32-C3, with an OLED screen and one touch pad. It has 32 moods, tells the time and the weather, reads you Indian market and news headlines, and plays four small games.

![DeskBuddy's face changing from happy to sleepy](docs/faces.gif)

*Drawn by the firmware's own code, rendered on a computer with [`tools/face_preview`](tools/face_preview).*

## What it does

- **Face:** 32 expressions drawn in code, with 4 eye styles. Pet it and it reacts. Leave it alone and it falls asleep.
- **Clock:** digital, analog, binary, stopwatch, timer (1, 5, 10, 25 or 60 minutes) and Pomodoro.
- **Weather:** current conditions, a 3-day forecast and India's air quality scale.
- **Info:** 9 pages with gold, markets, news and a quote.
- **Games:** Dino Runner, Flappy, Stack and Reaction Time. High scores are saved.
- **One touch pad for everything:** tap, or hold and let go. A small icon always shows what letting go will do.
- **Setup without a computer:** join the `DeskBuddy-Setup` hotspot (its password is on the screen) and enter your Wi-Fi. Setup knows 16 large cities. To choose any other city, use the [settings page](#settings-from-your-phone) afterwards.

![All 32 expressions](docs/all-faces.png)

![The four games: Dino Runner, Flappy, Stack and Reaction Time](docs/games.png)

Weather, Info and Server need the small feed program in `server/feed.py`, running on a Raspberry Pi or another Linux computer on the same network. The face, clock and games work without it. No paid API keys are needed.

---

## Hardware BOM

1. **ESP32-C3 Super Mini:** (Or equivalent ESP32-C3 board)
2. **0.96" I2C OLED Display:** SSD1306 (128x64 resolution, 0x3C address)
3. **TTP223 Capacitive Touch Sensor:** Single digital pin touch input
4. **Case:** I use the 3D-printed mini retro computer from [Tinytosh](https://makerworld.com/en/models/2270326-tinytosh-mini-retro-pc-smart-wifi-display-esp32) by Vladimir Gitsarev. It snaps together without screws. Download it from the author's page.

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

## Credits

The case is not my design. It is **Tinytosh** by [Vladimir Gitsarev](https://github.com/VladimirGitsarev): [3D model on MakerWorld](https://makerworld.com/en/models/2270326-tinytosh-mini-retro-pc-smart-wifi-display-esp32), [project on GitHub](https://github.com/VladimirGitsarev/Tinytosh). Tinytosh also has its own firmware. DeskBuddy's firmware is separate.

## License

Distributed under the MIT License. See [LICENSE](LICENSE) for details.
