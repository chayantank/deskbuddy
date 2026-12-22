#pragma once
// ============================================================================
// DeskBuddy — Clock App
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"
#include "time_service.h"
#include "touch_input.h"
#include "ui_kit.h"

enum class ClockMode {
    MODE_DIGITAL,
    MODE_ANALOG,
    MODE_BINARY,
    MODE_STOPWATCH,
    MODE_TIMER,
    MODE_POMODORO,
    COUNT
};

class AppClock {
public:
    void reloadSettings();   // after the settings page changed the Pomodoro lengths
    void begin(DisplayManager* dm, TimeService* timeSvc, Storage* storage);
    
    void onEnter();
    void onExit();
    void update();
    void render();
    void handleTouch(TouchEvent event);
    
private:
    void _nextMode();
public:
    bool isBusy() const { return _swRunning || _tmrRunning || _pomoRunning; }
    void tick();               // call every frame, on any screen
    bool takeTimerDone();      // true once when the timer or a pomodoro phase finishes
    bool hasSelect() const;    // does the check (hold + let go) do anything in this mode
private:
    DisplayManager* _dm = nullptr;
    TimeService* _time = nullptr;
    Storage* _storage = nullptr;
    
    ClockMode _mode = ClockMode::MODE_DIGITAL;
    
    // Stopwatch state
    unsigned long _swStart = 0;
    unsigned long _swElapsed = 0;
    bool _swRunning = false;
    
    // Timer state
    unsigned long _tmrDuration = 0;
    unsigned long _pausedAt = 0;      // last pause of the timer or Pomodoro (0 = none)
    unsigned long _tmrStart = 0;
    unsigned long _tmrRemaining = 0;
    bool _tmrRunning = false;
    int _tmrPresetIdx = 0;
    static const int TMR_PRESETS = 5;
    const int _tmrPresets[TMR_PRESETS] = {1, 5, 10, 25, 60}; // minutes; 25 = Pomodoro
    bool _tmrDone = false;
    unsigned long _modeShownAt = 0;   // flash the mode name briefly after a change

    // Pomodoro: 4 x (25 min focus + 5 min break), the 4th break is 15 min
    enum class Pomo { FOCUS, SHORT_BREAK, LONG_BREAK };
    Pomo _pomoPhase = Pomo::FOCUS;
    int _pomoRound = 1;                // 1..4
    int _pomoToday = 0;                // focus sessions finished since power-on
    bool _pomoRunning = false;
    unsigned long _pomoEnd = 0;        // millis() when the running phase ends
    unsigned long _pomoLeft = 25 * 60000UL;
    uint8_t _pomoMin[3] = {25, 5, 15};   // from Storage, set on the settings page
    unsigned long _pomoLength(Pomo p) const { return _pomoMin[(int)p] * 60000UL; }
    void _renderPomodoro();

    // Animation state
    UI::Roll _big;                     // the big digits of the current mode
    UI::Tween _modeDot, _chip;         // mode indicator, timer preset pill
    int _lastSec = -1;
    unsigned long _secAt = 0;          // millis() when the clock's second last changed
    float _secFrac(int s);
    int _chipX(int i) const;
    int _binCur[6] = {}, _binPrev[6] = {};
    unsigned long _binAt = 0;
    unsigned long _cheerAt = 0;        // celebration when a timer / pomodoro phase ends
    uint8_t _cheer = 0;                // 0 timer, 1 focus done, 2 break over
    void _renderCheer();
    
    // Render modes
    void _renderDigital();
    void _renderAnalog();
    void _renderBinary();
    void _renderStopwatch();
    void _renderTimer();
    
    void _drawHand(int cx, int cy, float angle, int length, bool thick = false);
};
