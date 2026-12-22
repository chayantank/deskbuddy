// ============================================================================
// DeskBuddy — Settings App Implementation
// ============================================================================
#include "app_settings.h"
#include "ui_kit.h"

void AppSettings::begin(DisplayManager* dm, Storage* storage, WifiManager* wifi, FaceRenderer* face) {
    _dm = dm;
    _storage = storage;
    _wifi = wifi;
    _face = face;
}

void AppSettings::onEnter() {
    _menuIndex = 0;
    _armedRow = -1;
    _enterAt = millis();
    _sel.snap(0); _scroll.snap(0);
    _scroll.spring = false;
    reloadValues();
}

// Also called when the phone settings page saves, so an open Settings screen shows the new values
void AppSettings::reloadValues() {
    if (_storage) {
        _autoCycle = _storage->getAutoCycle();
        _brightness = _storage->getBrightness();
        _is24h = _storage->getTimeFormat24();
        _isFlipped = _storage->getDisplayFlip();
        _eyeStyle = _storage->getEyeStyle();
        _sleepTimeout = _storage->getSleepTimeout();
    }
}

void AppSettings::onExit() {
}

void AppSettings::update() {
    if (_armedRow >= 0 && millis() - _armedAt > 3000) _armedRow = -1;   // "Sure?" times out
}

void AppSettings::handleTouch(TouchEvent event) {
    if (_armedRow >= 0 && millis() - _armedAt > 3000) _armedRow = -1;   // confirmation expired
    if (event == TouchEvent::TAP) {
        _menuIndex = (_menuIndex + 1) % NUM_SETTINGS;
        _armedRow = -1;
        _previewUntil = 0;
        _sel.set(_menuIndex);
        _scroll.set(constrain(_menuIndex - 1, 0, NUM_SETTINGS - 4));
    } else if (event == TouchEvent::LONG_PRESS) {
        // Destructive rows: the first press arms, a second press within 3 s does it
        _changedAt = millis();
        if ((_menuIndex == 8 || _menuIndex == 9) && _armedRow != _menuIndex) {
            _armedRow = _menuIndex;
            _armedAt = millis();
            return;
        }
        // Toggle/Change value
        switch (_menuIndex) {
            case 0: // Brightness
                _brightness = (_brightness + 1) % 4;
                if (_dm) _dm->setBrightness(_brightness);
                if (_storage) _storage->setBrightness(_brightness);
                break;
                
            case 1: // Time Format
                _is24h = !_is24h;
                if (_storage) _storage->setTimeFormat24(_is24h);
                break;
                
            case 2: // Display Flip
                _isFlipped = !_isFlipped;
                if (_dm) _dm->setFlip(_isFlipped);
                if (_storage) _storage->setDisplayFlip(_isFlipped);
                break;
                
            case 3: // Eye Style
                _eyeStyle = (_eyeStyle + 1) % (uint8_t)EyeStyle::COUNT;
                if (_face) _face->setEyeStyle((EyeStyle)_eyeStyle);
                if (_storage) _storage->setEyeStyle(_eyeStyle);
                break;
                
            case 4: // Expression Preview
                _previewExprIndex = (_previewExprIndex + 1) % (int)Expression::COUNT;
                if (_face) _face->setExpression((Expression)_previewExprIndex, 250);
                _previewUntil = millis() + 2500;
                break;
                
            case 5: // Pet Mood (Petting boost)
                if (_face) _face->setHappiness(100);
                break;
                
            case 6: // Sleep Timeout
                if (_sleepTimeout == 60000) _sleepTimeout = 120000;
                else if (_sleepTimeout == 120000) _sleepTimeout = 300000;
                else if (_sleepTimeout == 300000) _sleepTimeout = 600000;
                else _sleepTimeout = 60000; // loop back to 1m
                if (_storage) _storage->setSleepTimeout(_sleepTimeout);
                if (_face) _face->setSleepTimeout(_sleepTimeout);
                break;

            case 7: // Auto-cycle tabs
                _autoCycle = !_autoCycle;
                if (_storage) _storage->setAutoCycle(_autoCycle);
                break;

            case 8: // WiFi Reset
                if (_wifi) {
                    _wifi->disconnect();
                    if (_storage) _storage->setWifi("", "");
                    ESP.restart();
                }
                break;
                
            case 9: // Erase All
                if (_storage) _storage->eraseAll();
                ESP.restart();
                break;
        }
    }
}

// 7x7 row icons
static const char* const ICONS[AppSettings::NUM_SETTINGS][7] = {
    {"...#...", ".#...#.", "..###..", "#.###.#", "..###..", ".#...#.", "...#..."},   // brightness
    {"..###..", ".#...#.", "#..#..#", "#..##.#", "#.....#", ".#...#.", "..###.."},   // time format
    {"..#....", ".###...", "..#....", "..#.#..", "....#..", "...###.", "....#.."},   // flip
    {".......", "..###..", ".#...#.", "#..#..#", ".#...#.", "..###..", "......."},   // eye style
    {".#####.", "#.....#", "#.#.#.#", "#.....#", "#.###.#", "#.....#", ".#####."},   // face
    {".......", ".##.##.", "#######", "#######", ".#####.", "..###..", "...#..."},   // mood
    {"..###..", ".##....", "##.....", "##.....", "##.....", ".##..#.", "..###.."},   // sleep
    {"..####.", ".#...##", "#...###", "#......", "###...#", "##...#.", ".####.."},   // auto tabs
    {".#####.", "#.....#", "..###..", ".#...#.", "...#...", ".......", "...#..."},   // wifi
    {"...#...", "..#.#..", "..#.#..", ".#.#.#.", ".#...#.", "#..#..#", "#######"},   // factory reset
    {"..###..", ".#.#.#.", "#######", "#..#..#", "#######", ".#.#.#.", "..###.."},   // IP
};

static void icon7(Adafruit_SSD1306& d, int x, int y, int i) {
    for (int r = 0; r < 7; r++)
        for (int c = 0; c < 7; c++)
            if (ICONS[i][r][c] == '#') d.drawPixel(x + c, y + r, SSD1306_WHITE);
}

// Rounded pill that inverts what is under it, so text it slides over stays crisp
static void invertPill(Adafruit_SSD1306& d, int x, int y, int w, int h) {
    static const uint8_t IN[3] = {2, 1, 0};
    for (int r = 0; r < h; r++) {
        int k = r < 3 ? IN[r] : (h - 1 - r < 3 ? IN[h - 1 - r] : 0);
        if (y + r >= 12 && y + r < SCREEN_H) d.drawFastHLine(x + k, y + r, w - 2 * k, SSD1306_INVERSE);
    }
}

const char* AppSettings::_label(int idx, char* buf, size_t n) {
    static const char* const L[NUM_SETTINGS] = {"Brightness", "Time Fmt", "Screen Flip", "Eye Style", "Face",
        "Pet Mood", "Sleep in", "Auto Tabs", "Reset WiFi", "Factory Rst", "IP"};
    const char* val = "";
    switch (idx) {
        case 0: val = _brightness == 3 ? "100%" : (_brightness == 2 ? "75%" : (_brightness == 1 ? "50%" : "25%")); break;
        case 1: val = _is24h ? "24h" : "12h"; break;
        case 2: val = _isFlipped ? "ON" : "OFF"; break;
        case 3: val = _eyeStyle == 0 ? "Round" : (_eyeStyle == 1 ? "Square" : (_eyeStyle == 2 ? "Outline" : "Dots")); break;
        case 4:
            if (_face) {
                snprintf(buf, n, "#%d %s", _previewExprIndex + 1, _face->getExpressionName((Expression)_previewExprIndex));
                if (strlen(buf) > 12) snprintf(buf, n, "%s", _face->getExpressionName((Expression)_previewExprIndex));
            } else snprintf(buf, n, "%d/%d", _previewExprIndex + 1, (int)Expression::COUNT);
            val = buf; break;
        case 5:
            if (_face) snprintf(buf, n, "%d%% Happy", _face->getHappiness()); else snprintf(buf, n, "75%%");
            val = buf; break;
        case 6: snprintf(buf, n, "%d min", (int)(_sleepTimeout / 60000)); val = buf; break;
        case 7: val = _autoCycle ? "ON" : "OFF"; break;
        case 8: val = _armedRow == 8 ? "Sure?\xFB" : "\xFB"; break;
        case 9: val = _armedRow == 9 ? "Sure?\xFB" : "\xFB"; break;
        case 10: val = _wifi ? (snprintf(buf, n, "%s", _wifi->getIP().c_str()), buf) : "..."; break;   // read-only
    }
    _rowLabel = L[idx];
    return val;
}

void AppSettings::render() {
    if (!_dm) return;
    Adafruit_SSD1306& d = _dm->display();

    if (_face && millis() < _previewUntil) {   // Preview Face: show the real face for a moment
        _face->update();
        _face->render();
        return;
    }
    d.setFont();
    d.setTextSize(1);

    const int ROW = 12, TOP = 13;
    float scroll = _scroll.get() * ROW;
    int first = max(0, (int)(scroll / ROW) - 1);
    char buf[24];
    for (int idx = first; idx < NUM_SETTINGS && idx < first + 6; idx++) {
        int y = TOP + 1 + idx * ROW - (int)lroundf(scroll) + UI::rise(_enterAt, idx - first, 10);
        if (y < 4 || y > SCREEN_H) continue;
        const char* val = _label(idx, buf, sizeof(buf));
        icon7(d, 2, y, idx);
        d.setCursor(12, y);
        d.print(_rowLabel);
        int vx = SCREEN_W - 4 - _dm->iconTextWidth(val);
        if (idx == _menuIndex) {   // a fresh value slides in, with a little sparkle
            float e = UI::ease(_changedAt, 240);
            vx += (int)lroundf((1 - e) * 10);
            if (idx == _armedRow) vx += (int)lroundf(sinf((millis() - _armedAt) * 0.09f) * 2 * (1 - UI::ease(_armedAt, 400)));
        }
        _dm->printIconText(vx, y, val);
        if (idx == _menuIndex && millis() - _changedAt < 400 && _armedRow != idx)
            UI::sparkle(d, vx - 4, y + 1, millis() - _changedAt < 200 ? 2 : 1);
    }

    d.fillRect(0, SCREEN_H - 3, SCREEN_W, 3, SSD1306_BLACK);   // no half rows peeking in at the bottom

    // the selection pill springs to its row and inverts what it covers
    int py = TOP + (int)lroundf(_sel.get() * ROW - scroll);
    invertPill(d, 0, py, SCREEN_W - 2, 11);
    if (_armedRow == _menuIndex) {   // the 3 s to confirm, running out along the pill
        int w = (int)((SCREEN_W - 8) * (1.0f - min(1.0f, (millis() - _armedAt) / 3000.0f)));
        d.drawFastHLine(3, py + 9, w, SSD1306_BLACK);
    }
    // scrollbar
    for (int y = 13; y < SCREEN_H; y += 2) d.drawPixel(SCREEN_W - 1, y, SSD1306_WHITE);
    int th = (SCREEN_H - 13) * 4 / NUM_SETTINGS, ty = 13 + (int)((SCREEN_H - 13 - th) * _scroll.get() / (NUM_SETTINGS - 4));
    d.drawFastVLine(SCREEN_W - 1, ty, th, SSD1306_WHITE);

    snprintf(buf, sizeof(buf), "%d/%d", _menuIndex + 1, NUM_SETTINGS);
    UI::header(_dm, "SETTINGS", buf, _enterAt);
}
