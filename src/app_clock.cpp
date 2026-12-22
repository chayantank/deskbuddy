// ============================================================================
// DeskBuddy — Clock App Implementation
// ============================================================================
#include "app_clock.h"
#include "ui_kit.h"
#include "easing.h"
#include <math.h>

void AppClock::reloadSettings() {
    bool fresh = _pomoLeft == _pomoLength(_pomoPhase) && !_pomoRunning;
    for (int i = 0; i < 3; i++) _pomoMin[i] = _storage ? _storage->getPomoMin(i) : _pomoMin[i];
    if (fresh) _pomoLeft = _pomoLength(_pomoPhase);   // a session in progress keeps its time
}

void AppClock::begin(DisplayManager* dm, TimeService* timeSvc, Storage* storage) {
    _dm = dm;
    _time = timeSvc;
    _storage = storage;
    _tmrRemaining = _tmrPresets[0] * 60000UL;
    reloadSettings();
}

void AppClock::onEnter() {
    if (_storage) {
        uint8_t saved = _storage->getClockMode();
        if (saved < (uint8_t)ClockMode::COUNT) {
            _mode = (ClockMode)saved;
        }
    }
    _modeShownAt = 0;   // no name pill on open: the user came to read the time
    _modeDot.snap((int)_mode);
    _chip.snap(_chipX(_tmrPresetIdx));
}

void AppClock::onExit() {
    // nothing to clean up
}

// Runs every frame on every screen, so the stopwatch and timer keep going in the background
void AppClock::tick() {
    unsigned long now = millis();
    if (_swRunning) _swElapsed = now - _swStart;
    if (_tmrRunning) {
        if (now - _tmrStart >= _tmrDuration) {
            _tmrRunning = false;
            _tmrRemaining = 0;
            _tmrDone = true;
            _cheerAt = now; _cheer = 0;
            _mode = ClockMode::MODE_TIMER;      // the alarm opens the clock on the mode that rang
        } else {
            _tmrRemaining = _tmrDuration - (now - _tmrStart);
        }
    }
    if (_pausedAt && now - _pausedAt > 30 * 60000UL) {   // paused and forgotten for 30 min: start fresh
        _pausedAt = 0;
        unsigned long preset = _tmrPresets[_tmrPresetIdx] * 60000UL;
        if (!_tmrRunning && _tmrRemaining) _tmrRemaining = preset;
        if (!_pomoRunning) { _pomoPhase = Pomo::FOCUS; _pomoRound = 1; _pomoLeft = _pomoLength(Pomo::FOCUS); }
    }
    if (_pomoRunning) {
        if ((long)(now - _pomoEnd) >= 0) {   // phase over: load the next one, paused, and ring
            _cheerAt = now; _cheer = _pomoPhase == Pomo::FOCUS ? 1 : 2;
            if (_pomoPhase == Pomo::FOCUS) {
                _pomoToday++;
                _pomoPhase = _pomoRound < 4 ? Pomo::SHORT_BREAK : Pomo::LONG_BREAK;
            } else {
                _pomoRound = _pomoPhase == Pomo::LONG_BREAK ? 1 : _pomoRound + 1;
                _pomoPhase = Pomo::FOCUS;
            }
            _pomoRunning = false;
            _pomoLeft = _pomoLength(_pomoPhase);
            _tmrDone = true;
            _mode = ClockMode::MODE_POMODORO;
        } else {
            _pomoLeft = _pomoEnd - now;
        }
    }
}

void AppClock::update() {}

bool AppClock::takeTimerDone() {
    bool d = _tmrDone;
    _tmrDone = false;
    return d;
}

bool AppClock::hasSelect() const {
    return _mode == ClockMode::MODE_STOPWATCH || _mode == ClockMode::MODE_TIMER || _mode == ClockMode::MODE_POMODORO;
}

void AppClock::_nextMode() {
    _mode = (ClockMode)(((int)_mode + 1) % (int)ClockMode::COUNT);
    if (_storage) _storage->setClockMode((uint8_t)_mode);
    _modeShownAt = millis();
    _modeDot.set((int)_mode);
}

// Tap = next mode (timer idle: next preset, then next mode). Check = start / pause / reset.
void AppClock::handleTouch(TouchEvent event) {
    unsigned long preset = _tmrPresets[_tmrPresetIdx] * 60000UL;
    bool tmrIdle = !_tmrRunning && _tmrRemaining == preset;
    if (event == TouchEvent::TAP) {
        if (_mode == ClockMode::MODE_TIMER && tmrIdle && _tmrPresetIdx < TMR_PRESETS - 1) {
            _tmrPresetIdx++;
            _tmrRemaining = _tmrPresets[_tmrPresetIdx] * 60000UL;
            _chip.set(_chipX(_tmrPresetIdx));
        } else {
            if (_mode == ClockMode::MODE_TIMER && tmrIdle) { _tmrPresetIdx = 0; _tmrRemaining = _tmrPresets[0] * 60000UL; _chip.snap(_chipX(0)); }
            _nextMode();
        }
    } else if (event == TouchEvent::LONG_PRESS) {
        if (_mode == ClockMode::MODE_STOPWATCH) {
            if (_swRunning) _swRunning = false;                     // stop
            else if (_swElapsed > 0) _swElapsed = 0;                // reset
            else { _swStart = millis(); _swRunning = true; }        // start
        } else if (_mode == ClockMode::MODE_TIMER) {
            if (_tmrRunning) { _tmrRunning = false; _pausedAt = millis(); }       // pause
            else if (_tmrRemaining == 0) _tmrRemaining = preset;                  // done: reset
            else { _tmrRunning = true; _tmrDuration = _tmrRemaining; _tmrStart = millis(); }   // start / resume
        } else if (_mode == ClockMode::MODE_POMODORO) {
            if (_pomoRunning) { _pomoRunning = false; _pausedAt = millis(); }   // pause (keeps time left)
            else { _pomoEnd = millis() + _pomoLeft; _pomoRunning = true; }   // start / resume
        }
    }
}

// Sub-second phase for smooth sweeps: TimeService only gives whole seconds
float AppClock::_secFrac(int s) {
    if (s != _lastSec) { _lastSec = s; _secAt = millis(); }
    return min(millis() - _secAt, 999UL) / 1000.0f;
}

int AppClock::_chipX(int i) const { return 13 + i * 51 / 2; }

void AppClock::render() {
    if (!_dm || !_time) return;
    Adafruit_SSD1306& d = _dm->display();
    d.setFont();
    d.setTextSize(1);

    switch (_mode) {
        case ClockMode::MODE_DIGITAL:    _renderDigital(); break;
        case ClockMode::MODE_ANALOG:     _renderAnalog(); break;
        case ClockMode::MODE_BINARY:     _renderBinary(); break;
        case ClockMode::MODE_STOPWATCH:  _renderStopwatch(); break;
        case ClockMode::MODE_TIMER:      _renderTimer(); break;
        case ClockMode::MODE_POMODORO:   _renderPomodoro(); break;
        default: break;
    }
    if (millis() - _cheerAt < 2600 && _cheerAt) _renderCheer();
    unsigned long shown = millis() - _modeShownAt;
    if (shown < 1000) {   // the new mode's name pops up in a pill, with where it sits among the modes
        static const char* NAMES[] = {"DIGITAL", "ANALOG", "BINARY", "STOPWATCH", "TIMER", "POMODORO"};
        float e = shown < 800 ? UI::ease(_modeShownAt, 220) : 1.0f - UI::ease(_modeShownAt + 800, 200);
        int w = (int)(80 * e);
        if (w > 8) {
            d.fillRoundRect(64 - w / 2 - 2, 20, w + 4, 24, 5, SSD1306_BLACK);
            d.fillRoundRect(64 - w / 2, 22, w, 20, 4, SSD1306_WHITE);
            if (e > 0.85f) {
                d.setTextColor(SSD1306_BLACK);
                _dm->drawCenteredText(NAMES[(int)_mode], 25, 1);
                d.setTextColor(SSD1306_WHITE);
                float pos = _modeDot.get();
                for (int i = 0; i < (int)ClockMode::COUNT; i++) d.drawPixel(49 + i * 6, 37, SSD1306_BLACK);
                int px = (int)lroundf(49 + pos * 6);
                d.fillRect(px - 2, 36, 5, 3, SSD1306_BLACK);
            }
        }
    }
}

// When a timer or a pomodoro phase ends the big digits make way for a message in a pill,
// with sparkles bursting out of it and twinkling away
void AppClock::_renderCheer() {
    Adafruit_SSD1306& d = _dm->display();
    unsigned long t = millis() - _cheerAt;
    if (t >= 2400) return;
    static const char* MSG[] = {"TIME'S UP!", "NICE FOCUS!", "BREAK OVER"};
    d.fillRect(0, 12, SCREEN_W, 29, SSD1306_BLACK);
    float e = UI::ease(_cheerAt, 900);
    for (int i = 0; i < 12; i++) {
        float a = i * PI / 6 + (i & 1) * 0.25f;
        float dist = 10 + e * (i & 1 ? 34 : 54);
        int x = 64 + lroundf(cosf(a) * dist), y = constrain(26 + (int)lroundf(sinf(a) * dist * 0.25f), 16, 37);
        int r = (t / 140 + i) % 4 == 0 ? 1 : 2;      // twinkle
        if (t > 1500) r = (t / 140 + i) % 2;          // then fade out
        UI::sparkle(d, x, y, r);
    }
    float p = UI::ease(_cheerAt, 300);
    int w = (int)((UI::textW(MSG[_cheer]) + 12) * p);
    if (w > 10) {
        d.fillRoundRect(64 - w / 2 - 2, 18, w + 4, 16, 5, SSD1306_BLACK);
        d.fillRoundRect(64 - w / 2, 20, w, 12, 4, SSD1306_WHITE);
        if (p > 0.8f) { d.setTextColor(SSD1306_BLACK); _dm->drawCenteredText(MSG[_cheer], 22, 1); d.setTextColor(SSD1306_WHITE); }
    }
}

void AppClock::_renderDigital() {
    Adafruit_SSD1306& d = _dm->display();
    bool is24 = _storage ? _storage->getTimeFormat24() : true;
    _dm->drawCenteredText(_time->getFormattedDate().c_str(), 1 + UI::rise(_modeShownAt, 0, -6), 1);

    int h = _time->getHour(), m = _time->getMinute(), s = _time->getSecond();
    float frac = _secFrac(s);
    bool pm = h >= 12;
    if (!is24) h = h % 12 ? h % 12 : 12;

    char buf[10];
    snprintf(buf, sizeof(buf), is24 ? "%02d:%02d" : "%2d:%02d", h, m);
    _big.set(buf);
    int x = is24 ? 19 : 14, y = 18 + UI::rise(_modeShownAt, 1);
    _big.draw(d, x, y, 3);
    if (frac >= 0.5f) d.fillRect(x + 2 * 18 + 6, y, 6, 24, SSD1306_BLACK);   // colon blinks with the second
    if (!is24) {   // AM / PM in a small pill
        d.fillRoundRect(109, y + 2, 11, 19, 3, SSD1306_WHITE);
        d.setTextColor(SSD1306_BLACK);
        d.setCursor(112, y + 3); d.print(pm ? "P" : "A");
        d.setCursor(112, y + 12); d.print("M");
        d.setTextColor(SSD1306_WHITE);
    }

    // Seconds: a comet sweeping smoothly along a dotted track
    int ty = 54 + UI::rise(_modeShownAt, 2);
    for (int i = 0; i <= 60; i += 5) d.drawFastVLine(4 + i * 2, ty - (i % 15 ? 0 : 1), i % 15 ? 1 : 3, SSD1306_WHITE);
    int hx = 4 + (int)lroundf((s + frac) * 2);
    d.drawFastHLine(4, ty, hx - 4, SSD1306_WHITE);
    d.fillCircle(hx, ty, 2, SSD1306_WHITE);
}

void AppClock::_renderAnalog() {
    Adafruit_SSD1306& d = _dm->display();
    const int cx = SCREEN_W / 2, cy = 32, r = 30;
    float grow = UI::ease(_modeShownAt, 350);

    d.drawCircle(cx, cy, r, SSD1306_WHITE);
    for (int i = 0; i < 12; i++) {   // ticks, the quarters longer
        float a = i * PI / 6;
        int in = i % 3 ? r - 3 : r - 6;
        d.drawLine(cx + sinf(a) * in, cy - cosf(a) * in, cx + sinf(a) * (r - 1), cy - cosf(a) * (r - 1), SSD1306_WHITE);
    }

    int h = _time->getHour(), m = _time->getMinute(), s = _time->getSecond();
    float sec = s + _secFrac(s);   // the second hand sweeps instead of ticking
    float hAngle = (h % 12 + m / 60.0f) * PI / 6;
    float mAngle = (m + sec / 60.0f) * PI / 30;
    float sAngle = sec * PI / 30;
    _drawHand(cx, cy, hAngle, r * 0.5f * grow, true);
    _drawHand(cx, cy, mAngle, r * 0.78f * grow, true);
    int sx = cx + sinf(sAngle) * (r - 4) * grow, sy = cy - cosf(sAngle) * (r - 4) * grow;
    d.drawLine(cx - sinf(sAngle) * 6, cy + cosf(sAngle) * 6, sx, sy, SSD1306_WHITE);
    d.fillCircle(cx, cy, 3, SSD1306_WHITE);
    d.fillCircle(cx, cy, 1, SSD1306_BLACK);

    // Day and date either side of the dial
    String date = _time->getFormattedDate();   // "TUE, DEC 22"
    int y = 18 + UI::rise(_modeShownAt, 1);
    d.setCursor(6, y); d.print(date.substring(0, 3));
    d.setTextSize(2);
    d.setCursor(5, y + 12); d.print(date.substring(9));
    d.setTextSize(1);
    d.setCursor(105, y); d.print(date.substring(5, 8));
    bool is24 = _storage ? _storage->getTimeFormat24() : true;
    if (!is24) {
        d.fillRoundRect(104, y + 13, 19, 11, 3, SSD1306_WHITE);
        d.setTextColor(SSD1306_BLACK);
        d.setCursor(108, y + 15); d.print(h >= 12 ? "PM" : "AM");
        d.setTextColor(SSD1306_WHITE);
    }
}

void AppClock::_drawHand(int cx, int cy, float angle, int length, bool thick) {
    Adafruit_SSD1306& d = _dm->display();
    int px = cx + sinf(angle) * length;
    int py = cy - cosf(angle) * length;
    d.drawLine(cx, cy, px, py, SSD1306_WHITE);
    if (thick) {
        int ox = lroundf(cosf(angle)), oy = lroundf(sinf(angle));
        d.drawLine(cx + ox, cy + oy, px + ox, py + oy, SSD1306_WHITE);
    }
}

void AppClock::_renderBinary() {
    Adafruit_SSD1306& d = _dm->display();
    int h = _time->getHour(), m = _time->getMinute(), s = _time->getSecond();
    int vals[6] = {h / 10, h % 10, m / 10, m % 10, s / 10, s % 10};
    if (memcmp(vals, _binCur, sizeof(vals))) {
        memcpy(_binPrev, _binCur, sizeof(vals));
        memcpy(_binCur, vals, sizeof(vals));
        _binAt = millis();
    }
    float e = UI::ease(_binAt, 260);
    float pop = min(1.2f, (float)Easing::easeOutBack(Easing::clamp((millis() - _binAt) / 260.0f, 0, 1)));

    static const char* LBL[3] = {"H", "M", "S"};
    for (int g = 0; g < 3; g++) { d.setCursor(28 + g * 36, 1 + UI::rise(_modeShownAt, 0, -6)); d.print(LBL[g]); }
    for (int col = 0; col < 6; col++) {
        int bx = 22 + col * 16 + (col / 2) * 4;
        int bits = col == 0 ? 2 : (col % 2 == 0 ? 3 : 4);
        for (int row = 0; row < bits; row++) {
            int by = 50 - row * 10 + UI::rise(_modeShownAt, col, 10);
            bool on = vals[col] >> row & 1, was = _binPrev[col] >> row & 1;
            if (on && !was) {        // turning on: grows out with a little overshoot
                d.drawCircle(bx, by, 4, SSD1306_WHITE);
                d.fillCircle(bx, by, (int)lroundf(4 * pop), SSD1306_WHITE);
            } else if (!on && was && e < 1) {   // turning off: shrinks away
                d.drawCircle(bx, by, 4, SSD1306_WHITE);
                d.fillCircle(bx, by, (int)lroundf(4 * (1 - e)), SSD1306_WHITE);
            } else if (on) d.fillCircle(bx, by, 4, SSD1306_WHITE);
            else d.drawCircle(bx, by, 4, SSD1306_WHITE);
        }
        d.drawChar(bx - 2, 57, '0' + vals[col], SSD1306_WHITE, SSD1306_WHITE, 1);
    }
}

// Big MM:SS in the middle; the hint line at the bottom
void AppClock::_renderStopwatch() {
    Adafruit_SSD1306& d = _dm->display();
    unsigned long el = _swElapsed;
    char buf[12];
    snprintf(buf, sizeof(buf), "%02lu:%02lu", (el / 60000) % 60, (el / 1000) % 60);
    _big.set(buf);
    int y = 15 + UI::rise(_modeShownAt, 0);
    _big.draw(d, 2, y, 3);
    snprintf(buf, sizeof(buf), ".%02lu", (el % 1000) / 10);
    d.setTextSize(2);
    d.setCursor(91, y + 8);
    d.print(buf);
    d.setTextSize(1);

    // a bead runs round a track once a second while it counts
    int ty = 44 + UI::rise(_modeShownAt, 1);
    for (int x = 4; x < SCREEN_W - 4; x += 3) d.drawPixel(x, ty, SSD1306_WHITE);
    float p = (el % 1000) / 1000.0f;
    int bx = 4 + (int)(p * (SCREEN_W - 9));
    if (_swRunning || el) d.fillRoundRect(bx - 3, ty - 1, 7, 3, 1, SSD1306_WHITE);
    _dm->drawCenteredText(_swRunning ? "\xFB stop  tap next" : el ? "\xFB reset  tap next" : "\xFB start  tap next", 54, 1);
    UI::header(_dm, "STOPWATCH", _swRunning ? "RUN" : el ? "HELD" : "READY", _modeShownAt);
}

void AppClock::_renderTimer() {
    Adafruit_SSD1306& d = _dm->display();
    unsigned long preset = _tmrPresets[_tmrPresetIdx] * 60000UL;
    bool idle = !_tmrRunning && _tmrRemaining == preset;
    unsigned long left = _tmrRemaining + (_tmrRunning ? 999 : 0);
    char buf[12];
    snprintf(buf, sizeof(buf), "%02lu:%02lu", left / 60000, (left / 1000) % 60);
    _big.set(buf);
    int y = 14 + UI::rise(_modeShownAt, 0);
    _big.draw(d, 19, y, 3, !_tmrRunning);

    y = 41 + UI::rise(_modeShownAt, 1);
    if (idle) {   // presets as chips; the selected pill springs to the new one
        float cx = _chip.get();
        snprintf(buf, sizeof(buf), "%d", _tmrPresets[_tmrPresetIdx]);
        int pw = UI::textW(buf) + 7;
        d.fillRoundRect((int)lroundf(cx) - pw / 2, y - 1, pw, 10, 3, SSD1306_WHITE);
        for (int i = 0; i < TMR_PRESETS; i++) {
            snprintf(buf, sizeof(buf), "%d", _tmrPresets[i]);
            int x = _chipX(i) - UI::textW(buf) / 2 + 1;
            bool under = fabsf(cx - _chipX(i)) < pw / 2;
            d.setTextColor(under ? SSD1306_BLACK : SSD1306_WHITE);
            d.setCursor(x, y); d.print(buf);
        }
        d.setTextColor(SSD1306_WHITE);
    } else {
        unsigned long total = _tmrPresets[_tmrPresetIdx] * 60000UL;   // resumes restart _tmrDuration
        float pct = 100.0f * (1.0f - (float)_tmrRemaining / total);
        UI::bar(d, 4, y, SCREEN_W - 8, 7, pct);
    }

    if (_tmrRunning) _dm->drawCenteredText("\xFB pause  tap next", 54, 1);
    else if (_tmrRemaining == 0) _dm->drawCenteredText("DONE!  \xFB reset", 54, 1);
    else if (!idle) _dm->drawCenteredText("paused  \xFB resume", 54, 1);
    else _dm->drawCenteredText("\xFB start  tap time", 54, 1);
    snprintf(buf, sizeof(buf), "%d MIN", _tmrPresets[_tmrPresetIdx]);
    UI::header(_dm, "TIMER", buf, _modeShownAt);
}

// Focus: a seedling grows with the session. Break: a cup of tea steams.
static void seedling(Adafruit_SSD1306& d, int x, int base, float p, bool sway) {
    int h = 3 + (int)(p * 16);
    int lean = sway ? (int)lroundf(sinf(millis() / 900.0f) * 1.2f) : 0;
    d.drawLine(x, base, x + lean, base - h, SSD1306_WHITE);
    d.drawFastHLine(x - 4, base + 1, 9, SSD1306_WHITE);   // soil
    for (int k = 0; k < 3; k++) {   // a pair of leaves for each third of the session
        if (p < k / 3.0f + 0.05f) break;
        int ly = base - 3 - k * 5, lx = x + lean * (base - ly) / max(h, 1);
        int s = k == 2 ? 1 : -1;
        d.drawLine(lx, ly, lx + 3 * s, ly - 2, SSD1306_WHITE);
        d.drawPixel(lx + 2 * s, ly - 1, SSD1306_WHITE);
        d.drawLine(lx, ly - 1, lx - 3 * s, ly - 3, SSD1306_WHITE);
    }
    if (p > 0.95f) d.fillCircle(x + lean, base - h - 1, 2, SSD1306_WHITE);   // it blooms
}

static void teacup(Adafruit_SSD1306& d, int x, int base, bool steam) {
    d.drawRoundRect(x - 5, base - 7, 10, 8, 2, SSD1306_WHITE);
    d.drawCircle(x + 5, base - 4, 2, SSD1306_WHITE);
    d.drawFastHLine(x - 6, base + 1, 13, SSD1306_WHITE);
    if (!steam) return;
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 9; i++) {
            float ph = millis() / 300.0f + i * 0.7f + k * 2;
            int sy = base - 10 - i;
            if ((i + millis() / 160 + k * 4) % 9 < 6) d.drawPixel(x - 2 + k * 4 + (int)lroundf(sinf(ph) * 1.2f), sy, SSD1306_WHITE);
        }
}

void AppClock::_renderPomodoro() {
    Adafruit_SSD1306& d = _dm->display();
    char buf[24];
    if (_pomoPhase == Pomo::FOCUS) snprintf(buf, sizeof(buf), "FOCUS %d/4", _pomoRound);
    else snprintf(buf, sizeof(buf), _pomoPhase == Pomo::LONG_BREAK ? "LONG BREAK" : "BREAK");
    char title[24];
    strlcpy(title, buf, sizeof(title));

    unsigned long left = _pomoLeft + 999;   // show 25:00 until a full second has passed
    snprintf(buf, sizeof(buf), "%02lu:%02lu", left / 60000, (left / 1000) % 60);
    _big.set(buf);
    int y = 14 + UI::rise(_modeShownAt, 0);
    _big.draw(d, 22, y, 3, false);

    float pct = max(0.0f, 1.0f - (float)_pomoLeft / _pomoLength(_pomoPhase));   // lengths can shrink mid-session
    if (_pomoPhase == Pomo::FOCUS) seedling(d, 9, y + 22, pct, _pomoRunning);
    else teacup(d, 9, y + 22, _pomoRunning);

    int by = 42 + UI::rise(_modeShownAt, 1);
    UI::bar(d, 4, by, SCREEN_W - 8, 7, pct * 100);
    if (_pomoRunning) {   // the head of the bar breathes slowly while you work
        int hx = 6 + (int)(pct * (SCREEN_W - 12));
        int r = sinf(millis() / 640.0f) > 0 ? 3 : 2;
        d.fillCircle(hx, by + 3, r + 1, SSD1306_BLACK);
        d.fillCircle(hx, by + 3, r, SSD1306_WHITE);
    }
    bool fresh = _pomoLeft == _pomoLength(_pomoPhase);
    snprintf(buf, sizeof(buf), "%s  today %d", _pomoRunning ? "\xFB pause" : fresh ? "\xFB start" : "\xFB resume", _pomoToday);
    _dm->drawCenteredText(buf, 54, 1);

    UI::header(_dm, title, nullptr, _modeShownAt, 36);
    for (int i = 0; i < 4; i++) {   // this set's sessions: filled = done
        int x = 96 + i * 9;
        bool done = i < _pomoRound - 1 || (i == _pomoRound - 1 && _pomoPhase != Pomo::FOCUS);
        if (done) d.fillCircle(x, 4, 3, SSD1306_WHITE); else d.drawCircle(x, 4, 3, SSD1306_WHITE);
    }
}
