// ============================================================================
// DeskBuddy — Touch Input System Implementation
// ============================================================================
#include "touch_input.h"

void TouchInput::begin() {
    pinMode(PIN_TOUCH, INPUT);
    _touching = false;
    _lastReading = false;
}

unsigned long TouchInput::touchDuration() const {
    if (_touching) {
        return millis() - _touchStart;
    }
    return 0;
}

unsigned long TouchInput::timeSinceLastTouch() const {
    if (_touching) return 0;
    if (_touchEnd == 0) return millis(); // never touched
    return millis() - _touchEnd;
}

TouchEvent TouchInput::_emitEvent(TouchEvent evt) {
    if (_callback && evt != TouchEvent::NONE) {
        _callback(evt);
    }
    return evt;
}

TouchEvent TouchInput::update() {
    bool raw = digitalRead(PIN_TOUCH) == HIGH;
    unsigned long now = millis();

    // Debounce
    if (raw != _lastReading) _lastDebounceTime = now;
    _lastReading = raw;
    if (now - _lastDebounceTime < TOUCH_DEBOUNCE_MS) return TouchEvent::NONE;

    if (raw && !_touching) {
        _touching = true;
        _touchStart = now;
        _holdFired = false;
        return _emitEvent(TouchEvent::PRESS);
    }
    if (!raw && _touching) {
        _touching = false;
        _touchEnd = now;
        if (_holdFired) return TouchEvent::NONE;   // HOLD already acted; release is silent
        return _emitEvent(now - _touchStart < TOUCH_LONG_PRESS_MS ? TouchEvent::TAP : TouchEvent::LONG_PRESS);
    }
    if (_touching && !_holdFired && now - _touchStart >= TOUCH_HOLD_MS) {
        _holdFired = true;
        return _emitEvent(TouchEvent::HOLD);
    }
    return TouchEvent::NONE;
}
