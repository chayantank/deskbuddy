#pragma once
// ============================================================================
// DeskBuddy — Clock App
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"
#include "time_service.h"
#include "touch_input.h"

enum class ClockMode {
    MODE_DIGITAL,
    MODE_ANALOG,
    MODE_BINARY,
    MODE_STOPWATCH,
    MODE_TIMER,
    COUNT
};

class AppClock {
public:
    void begin(DisplayManager* dm, TimeService* timeSvc, Storage* storage);
    
    void onEnter();
    void onExit();
    void update();
    void render();
    void handleTouch(TouchEvent event);
    
private:
    void _nextMode();
public:
    bool isBusy() const { return _swRunning || _tmrRunning; }   // stopwatch or timer running
    void tick();               // call every frame, on any screen
    bool takeTimerDone();      // true once when the timer finishes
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
    unsigned long _tmrStart = 0;
    unsigned long _tmrRemaining = 0;
    bool _tmrRunning = false;
    int _tmrPresetIdx = 0;
    static const int TMR_PRESETS = 5;
    const int _tmrPresets[TMR_PRESETS] = {1, 5, 10, 25, 60}; // minutes; 25 = Pomodoro
    bool _tmrDone = false;
    unsigned long _modeShownAt = 0;   // flash the mode name briefly after a change
    
    // Render modes
    void _renderDigital();
    void _renderAnalog();
    void _renderBinary();
    void _renderStopwatch();
    void _renderTimer();
    
    void _drawHand(int cx, int cy, float angle, int length, bool thick = false);
};
