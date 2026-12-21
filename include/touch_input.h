#pragma once
// ============================================================================
// DeskBuddy — Touch Input System
// ============================================================================
#include <Arduino.h>
#include "config.h"

// One-touch gesture model, same meaning on every screen:
// Everything acts on release; the corner icon shows what letting go will do.
//   PRESS       finger down (instant; only games in play act on this)
//   TAP         released before TOUCH_LONG_PRESS_MS: next / main action, no double-tap wait
//   LONG_PRESS  released between TOUCH_LONG_PRESS_MS and TOUCH_HOLD_MS: select (check)
//   HOLD        still held at TOUCH_HOLD_MS (fires once, while held): the face's long pet only
//   BACK        released between TOUCH_HOLD_MS and TOUCH_CANCEL_MS: back one level (arrow)
//   released after TOUCH_CANCEL_MS: nothing (cross)
enum class TouchEvent {
    NONE,
    PRESS,
    TAP,
    LONG_PRESS,
    HOLD,
    BACK
};

// Callback function type
typedef void (*TouchCallback)(TouchEvent event);

class TouchInput {
public:
    void begin();
    TouchEvent update();  // Call every frame; returns event if one occurred
    
    // State queries
    bool isTouching() const { return _touching; }
    unsigned long touchDuration() const;
    unsigned long timeSinceLastTouch() const;
    unsigned long lastPressStart() const { return _touchStart; }
    
    // Register callback (optional)
    void setCallback(TouchCallback cb) { _callback = cb; }
    
private:
    bool _touching = false;
    bool _lastReading = false;
    
    unsigned long _touchStart = 0;
    unsigned long _touchEnd = 0;
    unsigned long _lastDebounceTime = 0;
    
    bool _holdFired = false;

    TouchCallback _callback = nullptr;
    
    TouchEvent _emitEvent(TouchEvent evt);
};
