// ============================================================================
// DeskBuddy — India Info App Implementation
// Tap = next page, Press = refresh now. News headlines rotate on their own.
// ============================================================================
#include "app_world_info.h"
#include "config.h"
#include <WiFi.h>
#include <HTTPClient.h>

static const unsigned long HEADLINE_MS = 9000;   // time per headline
static const unsigned long SCROLL_MS = 2500;     // time per 4-line window of a long headline

// Indian digit grouping: 124890 -> "1,24,890"
static String inr(long v) {
    bool neg = v < 0;
    String s = String(neg ? -v : v), out;
    int n = s.length();
    for (int i = 0; i < n; i++) {
        out += s[i];
        int left = n - 1 - i;
        if (left > 0 && (left == 3 || (left > 3 && (left - 3) % 2 == 0))) out += ',';
    }
    return neg ? "-" + out : out;
}

// 25562.55 -> "25,562.55" (Indian grouping on the whole part)
static String num(float v, int decimals) {
    long whole = (long)fabsf(v);
    String s = inr(whole);
    if (decimals > 0) {
        char frac[8];
        snprintf(frac, sizeof(frac), "%.*f", decimals, fabsf(v) - whole);
        s += (frac + 1);   // drop the leading "0"
    }
    return v < 0 ? "-" + s : s;
}

void AppWorldInfo::begin(DisplayManager* dm, Storage* storage) {
    _dm = dm;
    _storage = storage;
}

void AppWorldInfo::onEnter() {
    _headline = _lineOffset = 0;
    _pageTimer = millis();
    if (!_haveFeed || millis() - _lastFetch > INFO_REFRESH_MS) _fetch();
}

void AppWorldInfo::onExit() {}

void AppWorldInfo::update() {
    if (millis() - _lastFetch > INFO_REFRESH_MS) _fetch();
}

void AppWorldInfo::handleTouch(TouchEvent event) {
    if (event == TouchEvent::TAP) {
        _type = (InfoType)(((int)_type + 1) % (int)InfoType::COUNT);
        _headline = _lineOffset = 0;
        _pageTimer = millis();
    } else if (event == TouchEvent::LONG_PRESS) {
        _fetch();
    }
}

void AppWorldInfo::_fetch() {
    _lastFetch = millis();
    if (WiFi.status() != WL_CONNECTED) { _lastFetchFailed = true; return; }
    HTTPClient http;
    http.setTimeout(3000);   // LAN: normally answers in well under 100 ms
    _lastFetchFailed = true;
    if (http.begin(FEED_BASE "/feed")) {
        if (http.GET() == HTTP_CODE_OK) {
            JsonDocument doc;
            if (!deserializeJson(doc, http.getStream())) {
                _feed = doc;
                _haveFeed = true;
                _lastFetchFailed = false;
            }
        }
        http.end();
    }
}

// ------------------------------------------------------------------ render ---

void AppWorldInfo::render() {
    if (!_dm) return;
    Adafruit_SSD1306& d = _dm->display();
    d.setFont();
    d.setTextSize(1);
    d.setTextColor(SSD1306_WHITE);

    if (!_haveFeed) {
        _header("INDIA INFO");
        _dm->drawCenteredText(WiFi.status() != WL_CONNECTED ? "WiFi disconnected" : "Pi feed offline", 28, 1);
        _dm->drawCenteredText("\xFB retry", 42, 1);
        return;
    }

    switch (_type) {
        case InfoType::GOLD:          _renderGold(); break;
        case InfoType::MARKETS:       _renderMarkets(); break;
        case InfoType::MARKETS_MORE:  _renderMarketsMore(); break;
        case InfoType::NEWS_INDIA:    _renderNews("india", "INDIA NEWS"); break;
        case InfoType::NEWS_TOP:      _renderNews("top", "TOP STORIES"); break;
        case InfoType::NEWS_BUSINESS: _renderNews("business", "BUSINESS"); break;
        case InfoType::NEWS_SPORTS:   _renderNews("sports", "SPORTS"); break;
        case InfoType::NEWS_TECH:     _renderNews("tech", "TECH"); break;
        case InfoType::QUOTE:         _renderQuote(); break;
        default: break;
    }

    // Page dots, plus a hollow corner marker when the last refresh failed (showing older data)
    int total = (int)InfoType::COUNT, sp = 5, x0 = SCREEN_W / 2 - ((total - 1) * sp) / 2;
    for (int i = 0; i < total; i++) {
        if (i == (int)_type) d.fillRect(x0 + i * sp - 1, 62, 3, 2, SSD1306_WHITE);
        else d.drawPixel(x0 + i * sp, 63, SSD1306_WHITE);
    }
    if (_lastFetchFailed) d.drawRect(0, 60, 4, 4, SSD1306_WHITE);
}

void AppWorldInfo::_header(const char* title, const char* right) {
    Adafruit_SSD1306& d = _dm->display();
    d.setCursor(0, 1);
    d.print(title);
    if (right) {
        int16_t x1, y1; uint16_t w, h;
        d.getTextBounds(right, 0, 0, &x1, &y1, &w, &h);
        d.setCursor(SCREEN_W - w, 1);
        d.print(right);
    }
    d.drawFastHLine(0, 10, SCREEN_W, SSD1306_WHITE);
}

// Right-aligned "^ +12.30 (+0.45%)" with an up/down triangle
void AppWorldInfo::_drawChange(int y, float chg, float pct, int decimals) {
    Adafruit_SSD1306& d = _dm->display();
    char buf[28];
    snprintf(buf, sizeof(buf), "%s%s (%+.2f%%)", chg >= 0 ? "+" : "", num(chg, decimals).c_str(), pct);
    int16_t x1, y1; uint16_t w, h;
    d.getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
    int x = SCREEN_W - w;
    d.setCursor(x, y);
    d.print(buf);
    int ax = x - 7;
    if (chg >= 0) d.fillTriangle(ax, y + 6, ax + 4, y + 6, ax + 2, y + 1, SSD1306_WHITE);
    else d.fillTriangle(ax, y + 1, ax + 4, y + 1, ax + 2, y + 6, SSD1306_WHITE);
}

void AppWorldInfo::_renderGold() {
    Adafruit_SSD1306& d = _dm->display();
    JsonObject g = _feed["gold"];
    if (g.isNull()) { _header("GOLD"); _dm->drawCenteredText("No gold data yet", 30, 1); return; }
    _header("GOLD 24K IBJA", g["session"] | "");

    String big = "Rs" + inr(g["g24"] | 0L);
    d.setTextSize(2);
    d.setCursor(0, 14);
    d.print(big);
    d.setTextSize(1);

    d.setCursor(0, 32);
    d.print("10g");
    if (!g["chg"].isNull()) _drawChange(32, g["chg"] | 0.0f, g["pct"] | 0.0f, 0);

    d.setCursor(0, 42);
    d.print("22K Rs" + inr(g["g22"] | 0L));
    d.setCursor(0, 52);
    d.print("Silver Rs" + inr(g["silver_kg"] | 0L) + "/kg");
}

void AppWorldInfo::_renderMarkets() {
    Adafruit_SSD1306& d = _dm->display();
    JsonObject m = _feed["markets"];
    if (m.isNull()) { _header("MARKETS"); _dm->drawCenteredText("No market data yet", 30, 1); return; }
    String state = m["state"] | "";
    _header("MARKETS", state == "OPEN" ? "LIVE" : "CLOSED");

    const char* names[] = {"NIFTY 50", "SENSEX"};
    const char* keys[] = {"nifty", "sensex"};
    for (int i = 0; i < 2; i++) {
        JsonObject x = m[keys[i]];
        int y = 13 + i * 22;
        d.setCursor(0, y);
        d.print(names[i]);
        String v = num(x["v"] | 0.0f, 2);
        int16_t x1, y1; uint16_t w, h;
        d.getTextBounds(v.c_str(), 0, 0, &x1, &y1, &w, &h);
        d.setCursor(SCREEN_W - w, y);
        d.print(v);
        _drawChange(y + 9, x["chg"] | 0.0f, x["pct"] | 0.0f, 2);
    }
    d.setCursor(0, 53);
    d.print(m["trend"] | "");
}

void AppWorldInfo::_renderMarketsMore() {
    Adafruit_SSD1306& d = _dm->display();
    JsonObject m = _feed["markets"];
    if (m.isNull()) { _header("MARKETS"); _dm->drawCenteredText("No market data yet", 30, 1); return; }
    _header("MARKET MOOD", m["trend"] | "");

    struct Row { const char* label; const char* key; int dec; };
    const Row rows[] = {{"BANK", "banknifty", 0}, {"VIX", "vix", 2}, {"USD/INR", "usdinr", 2}};
    for (int i = 0; i < 3; i++) {
        JsonObject x = m[rows[i].key];
        int y = 13 + i * 10;
        char buf[28];
        d.setCursor(0, y);
        d.print(rows[i].label);
        snprintf(buf, sizeof(buf), "%s %+.2f%%", num(x["v"] | 0.0f, rows[i].dec).c_str(), (float)(x["pct"] | 0.0f));
        int16_t x1, y1; uint16_t w, h;
        d.getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
        d.setCursor(SCREEN_W - w, y);
        d.print(buf);
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "Nifty week %+.2f%%", (float)(m["nifty"]["week_pct"] | 0.0f));
    d.setCursor(0, 44);
    d.print(buf);
    snprintf(buf, sizeof(buf), "Stocks %d up %d down", (int)(m["adv"] | 0), (int)(m["dec"] | 0));
    d.setCursor(0, 53);
    d.print(buf);
}

// Word-wrap to 21-character lines (6 px font on 128 px)
int AppWorldInfo::_wrap(const char* text, String* lines, int maxLines) {
    const int W = 21;
    int n = 0;
    String word, line;
    for (const char* p = text;; p++) {
        if (*p == ' ' || *p == 0) {
            if (line.length() && line.length() + 1 + word.length() > W) {
                if (n < maxLines) lines[n++] = line;
                line = "";
            }
            while (word.length() > W) {   // very long word: hard split
                if (n < maxLines) lines[n++] = word.substring(0, W);
                word = word.substring(W);
            }
            if (word.length()) line += (line.length() ? " " : "") + word;
            word = "";
            if (*p == 0) break;
        } else {
            word += *p;
        }
    }
    if (line.length() && n < maxLines) lines[n++] = line;
    return n;
}

void AppWorldInfo::_renderNews(const char* key, const char* title) {
    Adafruit_SSD1306& d = _dm->display();
    JsonArray items = _feed["news"][key];
    int count = items.isNull() ? 0 : items.size();
    char pos[8];
    snprintf(pos, sizeof(pos), "%d/%d", count ? _headline + 1 : 0, count);
    _header(title, pos);
    if (!count) { _dm->drawCenteredText("No headlines yet", 30, 1); return; }

    String lines[8];
    int n = _wrap(items[_headline % count] | "", lines, 8);
    // Long headlines scroll by whole lines; then the next headline comes in
    unsigned long t = millis() - _pageTimer;
    int windows = max(1, n - 3);
    if (t > (unsigned long)(_lineOffset + 1) * (HEADLINE_MS / windows) && _lineOffset < windows - 1) _lineOffset++;
    if (t > HEADLINE_MS) {
        _headline = (_headline + 1) % count;
        _lineOffset = 0;
        _pageTimer = millis();
    }
    for (int i = 0; i < 4 && _lineOffset + i < n; i++) {
        d.setCursor(0, 14 + i * 11);
        d.print(lines[_lineOffset + i]);
    }
}

void AppWorldInfo::_renderQuote() {
    Adafruit_SSD1306& d = _dm->display();
    _header("QUOTE OF THE HOUR");
    String lines[5];
    int n = _wrap(_feed["quote"]["text"] | "", lines, 5);
    for (int i = 0; i < n; i++) {
        d.setCursor(0, 12 + i * 9);
        d.print(lines[i]);
    }
    String by = String("- ") + (const char*)(_feed["quote"]["by"] | "");
    int16_t x1, y1; uint16_t w, h;
    d.getTextBounds(by.c_str(), 0, 0, &x1, &y1, &w, &h);
    d.setCursor(SCREEN_W - w, 54);
    d.print(by);
}
