#include "app_server.h"
#include "config.h"
#include <WiFi.h>
#include "net_fetch.h"
#include <ArduinoJson.h>

void AppServer::begin(DisplayManager* dm, Storage* storage) {
    _dm = dm;
    _storage = storage;
}

void AppServer::onEnter() {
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
        }
        }
        return;
    }
    if (NetFetch::pending(FetchOwner::SERVER) || WiFi.status() != WL_CONNECTED) return;
    if (_lastFetchTime && millis() - _lastFetchTime < REFRESH_INTERVAL_MS) return;
    // 1.5 s: LAN, ~200 bytes
    if (NetFetch::start(FetchOwner::SERVER, FEED_BASE "/server", 1500)) _lastFetchTime = millis();
}

void AppServer::_bar(int x, int y, int w, int pct) {
    Adafruit_SSD1306& d = _dm->display();
    d.drawRect(x, y, w, 7, SSD1306_WHITE);
    int fill = constrain(pct, 0, 100) * (w - 2) / 100;
    if (fill > 0) d.fillRect(x + 1, y + 1, fill, 5, SSD1306_WHITE);
}

static void speed(char* out, size_t n, const char* label, long bps) {
    if (bps >= 1048576) snprintf(out, n, "%s%.1fM", label, bps / 1048576.0f);
    else snprintf(out, n, "%s%ldK", label, bps / 1024);
}

void AppServer::render() {
    if (!_dm) return;
    Adafruit_SSD1306& d = _dm->display();
    d.setTextSize(1);
    d.setCursor(0, 1);
    d.print(SERVER_DISPLAY_NAME);
    if (_hasData) {   // pulsing live dot; hollow when the last refresh failed
        if (_lastFailed) d.drawCircle(SCREEN_W - 4, 4, 2, SSD1306_WHITE);
        else if ((millis() / 500) % 2 == 0) d.fillCircle(SCREEN_W - 4, 4, 2, SSD1306_WHITE);
    }
    d.drawFastHLine(0, 10, SCREEN_W, SSD1306_WHITE);

    if (!_hasData) {
        _dm->drawCenteredText(WiFi.status() != WL_CONNECTED ? "WiFi disconnected" : "Pi unreachable", 28, 1);
        return;
    }
    char buf[24];
    if (_page == 0) {
        snprintf(buf, sizeof(buf), "CPU %3d%%", _cpuUsage);
        d.setCursor(0, 14); d.print(buf); _bar(54, 14, 74, _cpuUsage);
        snprintf(buf, sizeof(buf), "RAM %3d%%", _ramUsage);
        d.setCursor(0, 24); d.print(buf); _bar(54, 24, 74, _ramUsage);
        snprintf(buf, sizeof(buf), "%.1fC  fan %drpm", _cpuTemp, _fanSpeed);
        d.setCursor(0, 35); d.print(buf);
        char dn[12], up[12];
        speed(dn, sizeof(dn), "\x19", _downloadBps);
        speed(up, sizeof(up), "\x18", _uploadBps);
        snprintf(buf, sizeof(buf), "net %s/s %s/s", dn, up);
        d.setCursor(0, 45); d.print(buf);
        snprintf(buf, sizeof(buf), "uptime %dd %dh", _uptimeH / 24, _uptimeH % 24);
        d.setCursor(0, 55); d.print(buf);
    } else {
        for (int i = 0; i < _diskCount; i++) {
            int y = 14 + i * 12;
            d.setCursor(0, y); d.print(_diskName[i]);
            _bar(36, y, 64, _diskPct[i]);
            snprintf(buf, sizeof(buf), "%d%%", _diskPct[i]);
            d.setCursor(SCREEN_W - _dm->iconTextWidth(buf), y);
            d.print(buf);
        }
        if (_diskCount == 0) _dm->drawCenteredText("No disks reported", 30, 1);
    }
    for (int i = 0; i < 2; i++)   // page marks, bottom right
        d.fillRect(SCREEN_W - 9 + i * 5, 62, i == _page ? 3 : 1, 2, SSD1306_WHITE);
}
