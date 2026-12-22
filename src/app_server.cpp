#include "app_server.h"
#include "config.h"
#include <WiFi.h>
#include "net_fetch.h"
#include <ArduinoJson.h>
#include "ui_kit.h"

void AppServer::begin(DisplayManager* dm, Storage* storage) {
    _dm = dm;
    _storage = storage;
}

void AppServer::onEnter() {
    _enterAt = _pageAt = millis();
    _shownPage = _page; _dot.snap(_page);
    _lastFetchTime = 0;
    _poll();
}

void AppServer::onExit() {
}

void AppServer::update() {
    _poll();
}

void AppServer::handleTouch(TouchEvent event) {
    if (event == TouchEvent::TAP) _page = (_page + 1) % 2;   // data refreshes itself every 3 s
}

void AppServer::_poll() {
    bool ok; const char* body;
    if (NetFetch::take(FetchOwner::SERVER, ok, body)) {
        _lastFailed = true;
        JsonDocument doc;
        if (ok) {
        if (!deserializeJson(doc, body)) {
            _cpuTemp = doc["temp"] | 0.0f;
            _cpuUsage = doc["cpu"] | 0;
            _ramUsage = doc["ram"] | 0;
            _fanSpeed = doc["fan"] | 0;
            _downloadBps = doc["dn"] | 0L;
            _uploadBps = doc["up"] | 0L;
            _uptimeH = doc["uptime_h"] | 0;
            JsonArray disks = doc["disks"];
            _diskCount = 0;
            for (JsonObject x : disks) {
                if (_diskCount == MAX_DISKS) break;
                strlcpy(_diskName[_diskCount], x["name"] | "", sizeof(_diskName[0]));
                _diskPct[_diskCount++] = x["pct"] | 0;
            }
            _hasData = true;
            _lastFailed = false;
            _beatAt = millis();
            _bars[0].set(_cpuUsage); _bars[1].set(_ramUsage);
            snprintf(_tmp, sizeof(_tmp), "%d%%", _cpuUsage); _val[0].set(_tmp);
            snprintf(_tmp, sizeof(_tmp), "%d%%", _ramUsage); _val[1].set(_tmp);
            _cpuHist[_histHead] = _cpuUsage; _histHead = (_histHead + 1) % HIST; _histN++;
        }
        }
        return;
    }
    if (NetFetch::pending(FetchOwner::SERVER) || WiFi.status() != WL_CONNECTED) return;
    if (_lastFetchTime && millis() - _lastFetchTime < REFRESH_INTERVAL_MS) return;
    // 1.5 s: LAN, ~200 bytes
    if (NetFetch::start(FetchOwner::SERVER, FEED_BASE "/server", 1500)) _lastFetchTime = millis();
}

static void speed(char* out, size_t n, long bps) {
    if (bps >= 1048576) snprintf(out, n, "%.1fM/s", bps / 1048576.0f);
    else snprintf(out, n, "%ldK/s", bps / 1024);
}

// Heartbeat trace in the header: every sample that lands starts a beat at the right edge,
// which walks left until the next one (3 s). Flat and dotted when the Pi stopped answering.
void AppServer::_pulse(int x, int y, int w) {
    Adafruit_SSD1306& d = _dm->display();
    static const int8_t BEAT[7] = {0, -1, 1, -4, 3, -1, 0};
    int head = w - 1 - (int)((millis() - _beatAt) * w / REFRESH_INTERVAL_MS);
    int py = y;
    for (int i = 0; i < w; i++) {
        if (_lastFailed) { if (i % 3 == 0) d.drawPixel(x + i, y, SSD1306_WHITE); continue; }
        int k = i - head, ny = y + (k >= 0 && k < 7 ? BEAT[k] : 0);
        d.drawLine(x + i - 1, py, x + i, ny, SSD1306_WHITE);
        py = ny;
    }
}

static void fanGlyph(Adafruit_SSD1306& d, int cx, int cy, int rpm) {
    float rev = min(rpm / 2000.0f, 1.2f);   // a calm stand-in for the real speed
    float a = (millis() % 100000UL) / 1000.0f * rev * 2 * PI;
    for (int i = 0; i < 3; i++) {
        float b = a + i * 2 * PI / 3;
        d.drawLine(cx, cy, cx + lroundf(cosf(b) * 3), cy + lroundf(sinf(b) * 3), SSD1306_WHITE);
        d.drawPixel(cx + lroundf(cosf(b + 0.6f) * 3), cy + lroundf(sinf(b + 0.6f) * 3), SSD1306_WHITE);
    }
}

static void thermo(Adafruit_SSD1306& d, int x, int y, float c) {
    d.drawRoundRect(x + 1, y, 3, 6, 1, SSD1306_WHITE);
    d.fillCircle(x + 2, y + 6, 2, SSD1306_WHITE);
    int lvl = constrain((int)((c - 30) / 10), 0, 4);   // 30..70 C fills the stem
    d.drawFastVLine(x + 2, y + 5 - lvl, lvl + 1, SSD1306_WHITE);
}

void AppServer::render() {
    if (!_dm) return;
    Adafruit_SSD1306& d = _dm->display();
    d.setFont();
    d.setTextSize(1);
    if (_page != _shownPage) { _shownPage = _page; _pageAt = millis(); _dot.set(_page); }

    if (!_hasData) {
        UI::header(_dm, SERVER_DISPLAY_NAME, nullptr, _enterAt);
        if (WiFi.status() != WL_CONNECTED) _dm->drawCenteredText("WiFi disconnected", 30, 1);
        else if (!_lastFailed) { UI::loader(d, 64, 30); _dm->drawCenteredText("knocking on the Pi", 44, 1); }
        else _dm->drawCenteredText("Pi unreachable", 30, 1);
        return;
    }
    char buf[24];
    if (_page == 0) {
        const char* label[2] = {"CPU", "RAM"};
        for (int i = 0; i < 2; i++) {
            int y = 13 + i * 10 + UI::rise(_pageAt, i);
            d.setCursor(0, y); d.print(label[i]);
            _val[i].draw(d, 41 - _val[i].width(1), y, 1, atoi(_val[i].cur) >= atoi(_val[i].prev));
            float pct = _bars[i].get();
            UI::bar(d, 45, y, SCREEN_W - 45, 7, pct);
            // a bright notch sweeps along the fill once each time a sample lands
            unsigned long since = millis() - _beatAt;
            int fw = (int)lroundf(pct * (SCREEN_W - 49) / 100.0f);
            int sx = (int)(since * (fw + 8) / 600) - 4;
            if (since < 600 && sx >= 1 && sx < fw - 1) d.drawFastVLine(47 + sx, y + 2, 3, SSD1306_BLACK);
        }
        int y = 34 + UI::rise(_pageAt, 2);
        thermo(d, 0, y - 1, _cpuTemp);
        snprintf(buf, sizeof(buf), "%.1f%cC", _cpuTemp, (char)248);
        d.setCursor(8, y); d.print(buf);
        snprintf(buf, sizeof(buf), "%drpm", _fanSpeed);
        UI::textRight(d, SCREEN_W, y, buf);
        fanGlyph(d, SCREEN_W - UI::textW(buf) - 5, y + 3, _fanSpeed);

        y = 44 + UI::rise(_pageAt, 3);
        char dn[12], up[12];
        speed(dn, sizeof(dn), _downloadBps);
        speed(up, sizeof(up), _uploadBps);
        snprintf(buf, sizeof(buf), "\x19%s \x18%s", dn, up);
        d.setCursor(0, y); d.print(buf);
        snprintf(buf, sizeof(buf), "up %dd%dh", _uptimeH / 24, _uptimeH % 24);
        UI::textRight(d, SCREEN_W, y + 9 > 52 ? 52 : y + 9, buf);
        // CPU over the last minute
        int n = min(_histN, HIST), x0 = 0, base = 59;
        for (int i = 0; i < n; i++) {
            int v = _cpuHist[(_histHead - n + i + HIST) % HIST];
            int h = 1 + v * 6 / 100;
            d.drawFastVLine(x0 + i * 3, base - h + 1 + UI::rise(_pageAt, 4), h, SSD1306_WHITE);
        }
    } else {
        for (int i = 0; i < _diskCount; i++) {
            int y = 13 + i * 12 + UI::rise(_pageAt, i);
            d.setCursor(0, y); d.print(_diskName[i]);
            float grow = UI::ease(_pageAt + i * 60, 500);   // bars fill up as the page opens
            UI::bar(d, 32, y, 70, 7, _diskPct[i] * grow);
            snprintf(buf, sizeof(buf), "%d%%", (int)lroundf(_diskPct[i] * grow));
            UI::textRight(d, SCREEN_W, y, buf);
        }
        if (_diskCount == 0) _dm->drawCenteredText("No disks reported", 30, 1);
    }
    UI::header(_dm, SERVER_DISPLAY_NAME, nullptr, _enterAt, 26);
    _pulse(SCREEN_W - 26, 4, 26);
    UI::pageDots(d, 2, _dot.get(), SCREEN_W - 12);
}
