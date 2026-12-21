// ============================================================================
// DeskBuddy — Settings App Implementation
// ============================================================================
#include "app_settings.h"

void AppSettings::begin(DisplayManager* dm, Storage* storage, WifiManager* wifi, FaceRenderer* face) {
    _dm = dm;
    _storage = storage;
    _wifi = wifi;
    _face = face;
}

void AppSettings::onEnter() {
    _menuIndex = 0;
    _armedRow = -1;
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
    } else if (event == TouchEvent::LONG_PRESS) {
        // Destructive rows: the first press arms, a second press within 3 s does it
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

void AppSettings::_drawSettingRow(int y, const char* label, const char* valStr, bool selected) {
    Adafruit_SSD1306& d = _dm->display();
    
    if (selected) {
        d.fillRect(0, y - 1, SCREEN_W, 10, SSD1306_WHITE);
        d.setTextColor(SSD1306_BLACK);
    }
    
    d.setCursor(2, y);
    d.print(label);
    
    int16_t x1, y1;
    uint16_t w, h;
    d.getTextBounds(valStr, 0, 0, &x1, &y1, &w, &h);
    d.setCursor(SCREEN_W - w - 2, y);
    d.print(valStr);
    
    if (selected) {
        d.setTextColor(SSD1306_WHITE);
    }
}

void AppSettings::render() {
    if (!_dm) return;
    Adafruit_SSD1306& d = _dm->display();

    if (_face && millis() < _previewUntil) {   // Preview Face: show the real face for a moment
        _face->update();
        _face->render();
        return;
    }
    
    d.setTextSize(1);
    _dm->drawCenteredText("SETTINGS", 2, 1);
    d.drawLine(0, 12, SCREEN_W, 12, SSD1306_WHITE);
    
    // Calculate scroll window
    int startIdx = _menuIndex - 2;
    if (startIdx < 0) startIdx = 0;
    if (startIdx > NUM_SETTINGS - 4) startIdx = NUM_SETTINGS - 4;
    
    int yBase = 16;
    int yStep = 11;
    
    char buf[24];
    
    for (int i = 0; i < 4; i++) {
        int idx = startIdx + i;
        if (idx >= NUM_SETTINGS) break;
        
        const char* label = "";
        const char* val = "";
        
        switch (idx) {
            case 0: 
                label = "Brightness"; 
                val = _brightness == 3 ? "100%" : (_brightness == 2 ? "75%" : (_brightness == 1 ? "50%" : "25%"));
                break;
            case 1:
                label = "Time Fmt";
                val = _is24h ? "24h" : "12h";
                break;
            case 2:
                label = "Screen Flip";
                val = _isFlipped ? "ON" : "OFF";
                break;
            case 3:
                label = "Eye Style";
                val = _eyeStyle == 0 ? "Round" : (_eyeStyle == 1 ? "Square" : (_eyeStyle == 2 ? "Outline" : "Dots"));
                break;
            case 4:
                label = "Preview Face";
                if (_face) {
                    snprintf(buf, sizeof(buf), "%d %s", _previewExprIndex + 1, _face->getExpressionName((Expression)_previewExprIndex));
                } else {
                    snprintf(buf, sizeof(buf), "%d/%d", _previewExprIndex + 1, (int)Expression::COUNT);
                }
                val = buf;
                break;
            case 5:
                label = "Pet Mood";
                if (_face) {
                    snprintf(buf, sizeof(buf), "%d%% Happy", _face->getHappiness());
                } else {
                    snprintf(buf, sizeof(buf), "75%%");
                }
                val = buf;
                break;
            case 6:
                label = "Sleep in";
                snprintf(buf, sizeof(buf), "%d min", (int)(_sleepTimeout / 60000));
                val = buf;
                break;
            case 7:
                label = "Auto Tabs";
                val = _autoCycle ? "ON" : "OFF";
                break;
            case 8:
                label = "Reset WiFi";
                val = _armedRow == 8 ? "Sure? Press" : "Press";
                break;
            case 9:
                label = "Factory Rst";
                val = _armedRow == 9 ? "Sure? Press" : "Press";
                break;
        }
        
        _drawSettingRow(yBase + i * yStep, label, val, idx == _menuIndex);
    }
    
    // IP / version footer
    d.setTextSize(1);
    snprintf(buf, sizeof(buf), "IP: %s", _wifi ? _wifi->getIP().c_str() : "...");
    _dm->drawCenteredText(buf, 60 - 4, 1);
}
