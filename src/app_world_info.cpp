// ============================================================================
// DeskBuddy — India Info App Implementation
// Tap = next page, Press = refresh now. News headlines rotate on their own.
// ============================================================================
#include "app_world_info.h"
#include "config.h"
#include <WiFi.h>
#include "net_fetch.h"
#include "ui_kit.h"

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
    _pageTimer = _enterAt = _pageAt = _scrollAt = millis();
    _dot.snap((int)_type);
    if (!_haveFeed) _wantFetch = true;
    _poll();
}

void AppWorldInfo::onExit() {}

void AppWorldInfo::update() {
    _poll();
}

void AppWorldInfo::handleTouch(TouchEvent event) {
    if (event == TouchEvent::TAP) {
        _type = (InfoType)(((int)_type + 1) % (int)InfoType::COUNT);
        _headline = _lineOffset = 0;
        _pageTimer = _pageAt = _scrollAt = millis();
        _dot.set((int)_type);
    } else if (event == TouchEvent::LONG_PRESS) {
        _wantFetch = true;
    }
}

void AppWorldInfo::_poll() {
    bool ok; const char* body;
    if (NetFetch::take(FetchOwner::INFO, ok, body)) {
        JsonDocument doc;
        _lastFetchFailed = !ok || deserializeJson(doc, body) != DeserializationError::Ok;
        if (!_lastFetchFailed) { _feed = doc; _haveFeed = true; }
        _lastFetch = millis();
        _wantFetch = false;
        return;
    }
    if (NetFetch::pending(FetchOwner::INFO)) return;
    if (!_wantFetch && millis() - _lastFetch < INFO_REFRESH_MS) return;
    if (WiFi.status() != WL_CONNECTED) { _lastFetchFailed = true; return; }
    NetFetch::start(FetchOwner::INFO, FEED_BASE "/feed", 3000);   // busy: retried next frame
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
        if (WiFi.status() == WL_CONNECTED && NetFetch::pending(FetchOwner::INFO)) {
            UI::loader(d, 64, 30);
            _dm->drawCenteredText("fetching the news", 44, 1);
            return;
        }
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
    UI::pageDots(d, (int)InfoType::COUNT, _dot.get());
}

void AppWorldInfo::_header(const char* title, const char* right) {
    // ✓ refresh shows dots until the answer lands; a failed refresh (older data on screen) says "old"
    static const char* DOTS[] = {".", "..", "..."};
    if (_wantFetch) right = DOTS[(millis() / 300) % 3];
    else if (_lastFetchFailed && _haveFeed) right = "old";
    UI::header(_dm, title, right, _enterAt);
}

// "₹1,24,890" at size 1 or 2
static void rupees(Adafruit_SSD1306& d, int x, int y, long v, uint8_t size = 1) {
    UI::rupee(d, x, y, size);
    d.setTextSize(size);
    d.setCursor(x + 6 * size, y);
    d.print(inr(v));
    d.setTextSize(1);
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
    _header("GOLD 24K", g["session"] | "");

    int y = 14 + UI::rise(_pageAt, 0);
    UI::rupee(d, 0, y + 1, 2);
    _big.set(inr(g["g24"] | 0L).c_str());
    _big.draw(d, 13, y, 2, (g["chg"] | 0.0f) >= 0);
    // a glint passes over the coin-coloured number now and then
    unsigned long gl = (millis() - _pageAt + 1200) % 4000;
    if (gl < 400) {
        int gx = 13 + (int)(gl * (_big.width(2) + 16) / 400) - 8;
        for (int k = 0; k < 16; k++) if (k % 5 != 4) d.drawPixel(gx + k / 2, y + 15 - k, SSD1306_BLACK);
    }

    y = 32 + UI::rise(_pageAt, 1);
    d.setCursor(0, y);
    d.print("10g");
    if (!g["chg"].isNull()) _drawChange(y, g["chg"] | 0.0f, g["pct"] | 0.0f, 0);

    y = 42 + UI::rise(_pageAt, 2);
    d.setCursor(0, y); d.print("22K");
    rupees(d, 24, y, g["g22"] | 0L);
    y = 51 + UI::rise(_pageAt, 3);
    d.setCursor(0, y); d.print("Silver");
    rupees(d, 42, y, g["silver_kg"] | 0L);
    d.print("/kg");
}

void AppWorldInfo::_renderMarkets() {
    Adafruit_SSD1306& d = _dm->display();
    JsonObject m = _feed["markets"];
    if (m.isNull()) { _header("MARKETS"); _dm->drawCenteredText("No market data yet", 30, 1); return; }
    String state = m["state"] | "";
    bool open = state == "OPEN";
    _header("MARKETS", open ? "LIVE" : "CLOSED");
    if (open && (millis() / 600) % 2) d.fillCircle(SCREEN_W - 30, 4, 2, SSD1306_WHITE);   // live blink

    const char* names[] = {"NIFTY 50", "SENSEX"};
    const char* keys[] = {"nifty", "sensex"};
    for (int i = 0; i < 2; i++) {
        JsonObject x = m[keys[i]];
        int y = 13 + i * 21 + UI::rise(_pageAt, i);
        d.setCursor(0, y);
        d.print(names[i]);
        _idx[i].set(num(x["v"] | 0.0f, 2).c_str());
        _idx[i].draw(d, SCREEN_W - _idx[i].width(1) + 1, y, 1, (x["chg"] | 0.0f) >= 0);
        _drawChange(y + 9, x["chg"] | 0.0f, x["pct"] | 0.0f, 2);
    }
    int y = 53 + UI::rise(_pageAt, 2);
    d.setCursor(0, y);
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
        int y = 13 + i * 10 + UI::rise(_pageAt, i);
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
    d.setCursor(0, 43 + UI::rise(_pageAt, 3));
    d.print(buf);
    // Breadth: Nifty stocks up vs down as a split bar that fills in
    int adv = m["adv"] | 0, dec = m["dec"] | 0, y = 52 + UI::rise(_pageAt, 4);
    snprintf(buf, sizeof(buf), "%d\x1E", adv);
    d.setCursor(0, y); d.print(buf);
    snprintf(buf, sizeof(buf), "\x1F%d", dec);
    UI::textRight(d, SCREEN_W, y, buf);
    if (adv + dec > 0) {
        int x0 = 22, w = SCREEN_W - 44;
        int split = x0 + (int)(w * adv / (float)(adv + dec) * UI::ease(_pageAt + 150, 600));
        d.drawRoundRect(x0, y, w, 7, 3, SSD1306_WHITE);
        d.fillRoundRect(x0, y, max(split - x0, 0) + 1, 7, 3, SSD1306_WHITE);
        d.drawFastVLine(split, y - 1, 9, SSD1306_WHITE);
    }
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
    if (!count) { _header(title, pos); _dm->drawCenteredText("No headlines yet", 30, 1); return; }

    String lines[8];
    int n = _wrap(items[_headline % count] | "", lines, 8);
    // Long headlines glide up a line at a time; then the next headline rises in
    unsigned long t = millis() - _pageTimer;
    int windows = max(1, n - 3);
    if (t > (unsigned long)(_lineOffset + 1) * (HEADLINE_MS / windows) && _lineOffset < windows - 1) {
        _lineOffset++;
        _scrollAt = millis();
    }
    if (t > HEADLINE_MS) {
        _headline = (_headline + 1) % count;
        _lineOffset = 0;
        _pageTimer = _pageAt = _scrollAt = millis();
        n = _wrap(items[_headline % count] | "", lines, 8);
    }
    int glide = _lineOffset ? (int)lroundf((1.0f - UI::ease(_scrollAt, 350)) * 11) : 0;
    for (int i = -1; i < 5; i++) {
        int li = _lineOffset + i;
        if (li < 0 || li >= n) continue;
        d.setCursor(0, 14 + i * 11 + glide + (_lineOffset ? 0 : UI::rise(_pageAt, i, 10)));
        d.print(lines[li]);
    }
    d.fillRect(0, 57, SCREEN_W, 3, SSD1306_BLACK);   // clip the line coming up from below
    _header(title, pos);   // drawn last: clips the line leaving at the top
    if (n > 4) {           // how far through a long headline
        int th = 44 * 4 / n, ty = 13 + (44 - th) * _lineOffset / max(1, n - 4);
        d.drawFastVLine(SCREEN_W - 1, ty, th, SSD1306_WHITE);
    }
}

void AppWorldInfo::_renderQuote() {
    Adafruit_SSD1306& d = _dm->display();
    _header("QUOTE OF THE HOUR");
    String lines[5];
    int n = _wrap(_feed["quote"]["text"] | "", lines, 5);
    // typed out, a letter every 22 ms, with a blinking caret
    int budget = (millis() - _pageAt) / 22, cx = -1, cy = 0, total = 0;
    for (int i = 0; i < n; i++) total += lines[i].length();
    for (int i = 0; i < n && budget > 0; i++) {
        String part = lines[i].substring(0, min((int)lines[i].length(), budget));
        budget -= lines[i].length();
        d.setCursor(0, 13 + i * 9);
        d.print(part);
        if (budget <= 0) { cx = part.length() * 6; cy = 13 + i * 9; }
    }
    if (cx >= 0) { if ((millis() / 250) % 2) d.fillRect(cx, cy, 5, 7, SSD1306_WHITE); return; }
    String by = String("- ") + (const char*)(_feed["quote"]["by"] | "");
    int y = 51 + UI::rise(_pageAt + total * 22UL, 0);   // the author rises in once typed
    int16_t x1, y1; uint16_t w, h;
    d.getTextBounds(by.c_str(), 0, 0, &x1, &y1, &w, &h);
    d.setCursor(SCREEN_W - w, y);
    d.print(by);
}
