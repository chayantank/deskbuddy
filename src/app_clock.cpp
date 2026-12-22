// ============================================================================
// DeskBuddy — Clock App Implementation
// ============================================================================
#include "app_clock.h"
#include "fonts.h"
#include "icons.h"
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
            _mode = ClockMode::MODE_TIMER;      // the alarm opens the clock on the mode that rang
        } else {
            _tmrRemaining = _tmrDuration - (now - _tmrStart);
        }
    }
    if (_pomoRunning) {
        if ((long)(now - _pomoEnd) >= 0) {   // phase over: load the next one, paused, and ring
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
}

// Tap = next mode (timer idle: next preset, then next mode). Check = start / pause / reset.
void AppClock::handleTouch(TouchEvent event) {
    unsigned long preset = _tmrPresets[_tmrPresetIdx] * 60000UL;
    bool tmrIdle = !_tmrRunning && _tmrRemaining == preset;
    if (event == TouchEvent::TAP) {
        if (_mode == ClockMode::MODE_TIMER && tmrIdle && _tmrPresetIdx < TMR_PRESETS - 1) {
            _tmrPresetIdx++;
            _tmrRemaining = _tmrPresets[_tmrPresetIdx] * 60000UL;
        } else {
            if (_mode == ClockMode::MODE_TIMER && tmrIdle) { _tmrPresetIdx = 0; _tmrRemaining = _tmrPresets[0] * 60000UL; }
            _nextMode();
        }
    } else if (event == TouchEvent::LONG_PRESS) {
        if (_mode == ClockMode::MODE_STOPWATCH) {
            if (_swRunning) _swRunning = false;                     // stop
            else if (_swElapsed > 0) _swElapsed = 0;                // reset
            else { _swStart = millis(); _swRunning = true; }        // start
        } else if (_mode == ClockMode::MODE_TIMER) {
            if (_tmrRunning) _tmrRunning = false;                   // pause
            else if (_tmrRemaining == 0 || !tmrIdle) _tmrRemaining = preset;   // done or paused: reset
            else { _tmrRunning = true; _tmrDuration = preset; _tmrStart = millis(); }   // start
        } else if (_mode == ClockMode::MODE_POMODORO) {
            if (_pomoRunning) _pomoRunning = false;                 // pause (keeps time left)
            else { _pomoEnd = millis() + _pomoLeft; _pomoRunning = true; }   // start / resume
        }
    }
}

void AppClock::render() {
    if (!_dm || !_time) return;
    
    switch (_mode) {
        case ClockMode::MODE_DIGITAL:    _renderDigital(); break;
        case ClockMode::MODE_ANALOG:     _renderAnalog(); break;
        case ClockMode::MODE_BINARY:     _renderBinary(); break;
        case ClockMode::MODE_STOPWATCH:  _renderStopwatch(); break;
        case ClockMode::MODE_TIMER:      _renderTimer(); break;
        case ClockMode::MODE_POMODORO:   _renderPomodoro(); break;
        default: break;
    }
    if (millis() - _modeShownAt < 1000) {   // name the new mode for a moment
        static const char* NAMES[] = {"DIGITAL", "ANALOG", "BINARY", "STOPWATCH", "TIMER", "POMODORO"};
        Adafruit_SSD1306& d = _dm->display();
        d.setFont();
        d.fillRoundRect(28, 26, 72, 13, 3, SSD1306_BLACK);
        d.fillRoundRect(30, 27, 68, 11, 3, SSD1306_WHITE);
        d.setTextColor(SSD1306_BLACK);
        _dm->drawCenteredText(NAMES[(int)_mode], 29, 1);
        d.setTextColor(SSD1306_WHITE);
    }
}

void AppClock::_renderDigital() {
    Adafruit_SSD1306& d = _dm->display();
    
    bool is24 = _storage ? _storage->getTimeFormat24() : true;
    
    // Header: Live date (e.g. FRI, JUL 24)
    d.setFont();
    d.setTextSize(1);
    _dm->drawCenteredText(_time->getFormattedDate().c_str(), 2, 1);
    d.drawFastHLine(0, 12, SCREEN_W, SSD1306_WHITE);
    
    int h = _time->getHour();
    int m = _time->getMinute();
    int s = _time->getSecond();
    
    bool pm = false;
    if (!is24) {
        pm = h >= 12;
        if (h == 0) h = 12;
        else if (h > 12) h -= 12;
    }
    
    // Jumbo Size 3 time string (90px wide, 24px tall)
    char timeStr[10];
    snprintf(timeStr, sizeof(timeStr), is24 ? "%02d%c%02d" : "%2d%c%02d", h, s % 2 ? ' ' : ':', m);
    
    // Draw Jumbo bold digits
    d.setTextSize(3);
    d.setCursor(19, 20);
    d.print(timeStr);
    
    // 12h AM / PM badge
    d.setTextSize(1);
    if (!is24) {
        d.setCursor(111, 20);
        d.print(pm ? "P" : "A");
        d.setCursor(111, 30);
        d.print("M");
    }
    
    // Footer: Seconds Progress Track & Status
    d.drawFastHLine(0, 52, SCREEN_W, SSD1306_WHITE);
    int secW = (s * (SCREEN_W - 4)) / 59;
    if (secW > 0) {
        d.fillRect(2, 55, secW, 4, SSD1306_WHITE);
    }
}

void AppClock::_renderAnalog() {
    Adafruit_SSD1306& d = _dm->display();
    
    int cx = SCREEN_W / 2;
    int cy = 32;
    int r = 30;
    
    // Clock face
    d.drawCircle(cx, cy, r, SSD1306_WHITE);
    for (int i = 0; i < 12; i++) {
        float angle = i * 30.0f * (M_PI / 180.0f);
        int px1 = cx + sinf(angle) * (r - 2);
        int py1 = cy - cosf(angle) * (r - 2);
        int px2 = cx + sinf(angle) * r;
        int py2 = cy - cosf(angle) * r;
        d.drawLine(px1, py1, px2, py2, SSD1306_WHITE);
    }
    
    int h = _time->getHour();
    int m = _time->getMinute();
    int s = _time->getSecond();
    
    // Angles
    float hAngle = (h % 12 + m / 60.0f) * 30.0f * (M_PI / 180.0f);
    float mAngle = (m + s / 60.0f) * 6.0f * (M_PI / 180.0f);
    float sAngle = s * 6.0f * (M_PI / 180.0f);
    
    // Hands
    _drawHand(cx, cy, hAngle, r * 0.5f, true);
    _drawHand(cx, cy, mAngle, r * 0.8f, true);
    _drawHand(cx, cy, sAngle, r * 0.9f, false);
    
    // Center dot
    d.fillCircle(cx, cy, 2, SSD1306_WHITE);
}

void AppClock::_drawHand(int cx, int cy, float angle, int length, bool thick) {
    Adafruit_SSD1306& d = _dm->display();
    int px = cx + sinf(angle) * length;
    int py = cy - cosf(angle) * length;
    
    d.drawLine(cx, cy, px, py, SSD1306_WHITE);
    if (thick) {
        // draw slightly offset lines to make it thicker
        int ox = cosf(angle) * 1;
        int oy = sinf(angle) * 1;
        d.drawLine(cx + ox, cy + oy, px + ox, py + oy, SSD1306_WHITE);
        d.drawLine(cx - ox, cy - oy, px - ox, py - oy, SSD1306_WHITE);
    }
}

void AppClock::_renderBinary() {
    Adafruit_SSD1306& d = _dm->display();
    
    int h = _time->getHour();
    int m = _time->getMinute();
    int s = _time->getSecond();
    
    // H, M, S as BCD
    int h10 = h / 10, h1 = h % 10;
    int m10 = m / 10, m1 = m % 10;
    int s10 = s / 10, s1 = s % 10;
    
    int vals[6] = {h10, h1, m10, m1, s10, s1};
    
    int startX = 20;
    int gapX = 16;
    int gapY = 12;
    int startY = 50;
    
    d.setFont();
    d.setTextSize(1);
    
    // Header labels
    d.setCursor(startX + gapX/2 - 2, 4); d.print("H");
    d.setCursor(startX + 2*gapX + gapX/2 - 2, 4); d.print("M");
    d.setCursor(startX + 4*gapX + gapX/2 - 2, 4); d.print("S");
    
    for (int col = 0; col < 6; col++) {
        for (int row = 0; row < 4; row++) {
            // Check if this bit is valid for this column (e.g., tens of hours only needs 2 bits)
            if (col == 0 && row > 1) continue;
            if ((col == 2 || col == 4) && row > 2) continue;
            
            int bx = startX + col * gapX;
            int by = startY - row * gapY;
            
            bool isOn = (vals[col] & (1 << row)) != 0;
            
            if (isOn) {
                d.fillCircle(bx, by, 4, SSD1306_WHITE);
            } else {
                d.drawCircle(bx, by, 4, SSD1306_WHITE);
            }
        }
    }
}

void AppClock::_renderStopwatch() {
    Adafruit_SSD1306& d = _dm->display();
    
    d.setFont();
    d.setTextSize(1);
    _dm->drawCenteredText("STOPWATCH", 4, 1);
    
    unsigned long ms = _swElapsed % 1000;
    unsigned long sec = (_swElapsed / 1000) % 60;
    unsigned long min = (_swElapsed / 60000) % 60;
    
    char buf[16];
    snprintf(buf, sizeof(buf), "%02lu:%02lu.%03lu", min, sec, ms);
    
    d.setTextSize(2);
    int16_t x1, y1;
    uint16_t w, h;
    d.getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
    d.setCursor((SCREEN_W - w) / 2, 28);
    d.print(buf);
    
    d.setTextSize(1);
    _dm->drawCenteredText(_swRunning ? "\xFB stop  tap next" : _swElapsed ? "\xFB reset  tap next" : "\xFB start  tap next", 52, 1);
}

void AppClock::_renderTimer() {
    Adafruit_SSD1306& d = _dm->display();
    
    d.setFont();
    d.setTextSize(1);
    _dm->drawCenteredText("TIMER", 4, 1);
    
    unsigned long sec = (_tmrRemaining / 1000) % 60;
    unsigned long min = (_tmrRemaining / 60000);
    
    char buf[16];
    snprintf(buf, sizeof(buf), "%02lu:%02lu", min, sec);
    
    d.setTextSize(2);
    int16_t x1, y1;
    uint16_t w, h;
    d.getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
    d.setCursor((SCREEN_W - w) / 2, 28);
    d.print(buf);
    
    d.setTextSize(1);
    if (_tmrRunning) {
        _dm->drawCenteredText("\xFB pause  tap next", 54, 1);
        
        // Progress bar
        float pct = 1.0f - ((float)_tmrRemaining / _tmrDuration);
        _dm->drawProgressBar(14, 46, 100, 4, (uint8_t)(pct * 100));
    } else {
        if (_tmrRemaining == 0) {
            _dm->drawCenteredText("DONE!  \xFB reset", 52, 1);
        } else if (_tmrRemaining != _tmrPresets[_tmrPresetIdx] * 60000UL) {
            _dm->drawCenteredText("paused  \xFB reset", 52, 1);
        } else {
            _dm->drawCenteredText("\xFB start  tap time", 52, 1);
        }
    }
}

void AppClock::_renderPomodoro() {
    Adafruit_SSD1306& d = _dm->display();
    d.setFont();
    d.setTextSize(1);
    char buf[24];
    if (_pomoPhase == Pomo::FOCUS) snprintf(buf, sizeof(buf), "FOCUS %d/4", _pomoRound);
    else snprintf(buf, sizeof(buf), _pomoPhase == Pomo::LONG_BREAK ? "LONG BREAK" : "BREAK");
    d.setCursor(0, 1);
    d.print(buf);
    for (int i = 0; i < 4; i++) {   // this set's sessions: filled = done
        int x = 88 + i * 9;
        bool done = i < _pomoRound - 1 || (i == _pomoRound - 1 && _pomoPhase != Pomo::FOCUS);
        if (done) d.fillCircle(x, 4, 3, SSD1306_WHITE); else d.drawCircle(x, 4, 3, SSD1306_WHITE);
    }
    d.drawFastHLine(0, 10, SCREEN_W, SSD1306_WHITE);

    unsigned long left = _pomoLeft + 999;   // show 25:00 until a full second has passed
    snprintf(buf, sizeof(buf), "%02lu:%02lu", left / 60000, (left / 1000) % 60);
    d.setTextSize(3);
    d.setCursor((SCREEN_W - 90) / 2, 16);
    d.print(buf);
    d.setTextSize(1);

    float pct = max(0.0f, 1.0f - (float)_pomoLeft / _pomoLength(_pomoPhase));   // lengths can shrink mid-session
    _dm->drawProgressBar(4, 43, SCREEN_W - 8, 4, (uint8_t)(pct * 100));
    bool fresh = _pomoLeft == _pomoLength(_pomoPhase);
    snprintf(buf, sizeof(buf), "%s  today %d", _pomoRunning ? "\xFB pause" : fresh ? "\xFB start" : "\xFB resume", _pomoToday);
    _dm->drawCenteredText(buf, 54, 1);
}
