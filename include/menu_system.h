#pragma once
// ============================================================================
// DeskBuddy — Menu System
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"
#include "touch_input.h"

enum class AppID {
    FACE = 0,
    CLOCK = 1,
    WEATHER = 2,
    WORLD_INFO = 3,
    SERVER = 4,
    GAMES = 5,
    SETTINGS = 6,
    NONE = 255
};

class MenuSystem {
public:
    void begin(DisplayManager* dm);
    void update();
    void render();
    
    void handleTouch(TouchEvent event);
    
    bool isActive() const { return _active; }
    void show(AppID from = AppID::FACE);   // the 10 s timeout returns to `from`
    void keepAlive() { _lastInteractionTime = millis(); }
    void hide();
    
    AppID getSelectedApp() const { return _selectedApp; }
    void clearSelectedApp() { _selectedApp = AppID::NONE; }
    
private:
    AppID _returnApp = AppID::FACE;
    DisplayManager* _dm = nullptr;
    bool _active = false;

    int32_t _target = 0;          // item counter, never wraps (index = _target mod count)
    float _pos = 0, _vel = 0;     // carousel position in items, sprung toward _target
    float _tail = 0;              // page indicator tail, trails _pos
    int8_t _currentIndex = 0;

    AppID _selectedApp = AppID::NONE;
    AppID _openApp = AppID::NONE; // chosen, zoom animation still playing
    unsigned long _openAt = 0;

    unsigned long _lastInteractionTime = 0;
    unsigned long _shownAt = 0, _changedAt = 0, _lastTick = 0;

    void _drawIcon(int idx, int16_t cx, int16_t cy, float scale, bool live, unsigned long t);
    uint8_t _opens = 0;   // menus shown since power-on (usage hint for the first 3)
};
