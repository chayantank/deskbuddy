// ============================================================================
// DeskBuddy — Reaction Time Game Implementation
// ============================================================================
#include "game_reaction.h"
#include "easing.h"

using namespace GameFx;

GameReaction::GameReaction(DisplayManager* dm, Storage* storage, FaceRenderer* face)
    : _dm(dm), _storage(storage), _face(face) {
}

void GameReaction::_set(int state) {
    _state = state;
    _stateStartTime = millis();
}

void GameReaction::onEnter() {
    _set(0);
    _bestTime = _storage ? _storage->getReactionBest() : 9999;
    if (_face) _face->setExpression(Expression::PLAYFUL, 200);
}

void GameReaction::update() {
    _fx.update(0.05f);
    if (_state == 1 && millis() >= _targetTime) {
        _set(2);   // GO!
        if (_face) _face->setExpression(Expression::SURPRISED, 100);
    }
}

void GameReaction::handleTouch(TouchEvent event) {
    if (event != TouchEvent::TAP) return;
    unsigned long now = millis();

    if (_state == 0 || ((_state == 3 || _state == 4) && now - _stateStartTime > 300 + 550)) {
        _set(1);
        _targetTime = now + random(1800, 4500);
        if (_face) _face->setExpression(Expression::NEUTRAL, 200);
    } else if (_state == 1) {
        _set(4);   // jumped the gun
        _shake.kick(3, 300);
        if (_face) _face->setExpression(Expression::ANGRY, 200);
    } else if (_state == 2) {
        _lastTime = now - _stateStartTime;
        _set(3);
        _newBest = _lastTime < _bestTime;
        if (_newBest) {
            _bestTime = _lastTime;
            if (_storage) _storage->setReactionBest(_bestTime);
            if (_face) _face->setExpression(Expression::EXCITED, 200);
        } else if (_face) _face->setExpression(Expression::HAPPY, 200);
    }
}

static const char* rating(int ms) {
    return ms < 180 ? "LIGHTNING!" : ms < 230 ? "SUPER FAST" : ms < 300 ? "QUICK" : ms < 400 ? "NOT BAD" : "SLEEPY...";
}

void GameReaction::render() {
    Adafruit_SSD1306& d = _dm->display();
    unsigned long now = millis(), t = now - _stateStartTime;
    char buf[24];
    d.setTextSize(1);

    if (_state == 0) {
        // A lamp that breathes, waiting to be armed
        float br = 0.5f + 0.5f * sinf(now / 300.0f);
        d.drawCircle(64, 38, 7 + (int)roundf(br * 2), SSD1306_WHITE);
        d.fillCircle(64, 38, 3, SSD1306_WHITE);
        for (int i = 0; i < 8; i++) {
            float a = i * PI / 4 + now / 900.0f;
            d.drawPixel(64 + (int)roundf(cosf(a) * 13), 38 + (int)roundf(sinf(a) * 13), SSD1306_WHITE);
        }
        if (_bestTime < 9999) snprintf(buf, sizeof buf, "BEST %dms", _bestTime);
        drawReady(_dm, "REACTION", _bestTime < 9999 ? buf : nullptr, _stateStartTime, 2, 54);
    } else if (_state == 1) {
        // The buddy stares, a spinner ticks round: tap only when the screen flashes
        drawEyes(d, 64, 26, Eyes::LOOK, sinf(now / 700.0f), 2);
        for (int i = 0; i < 12; i++) {
            float a = i * PI / 6 - PI / 2;
            bool lit = ((now / 90) % 12) == (unsigned)i || ((now / 90) + 11) % 12 == (unsigned)i;
            int x = 64 + (int)roundf(cosf(a) * 21), y = 26 + (int)roundf(sinf(a) * 16);
            if (lit) d.fillRect(x - 1, y - 1, 3, 3, SSD1306_WHITE); else d.drawPixel(x, y, SSD1306_WHITE);
        }
        int dots = (now / 350) % 4;
        snprintf(buf, sizeof buf, "wait for it%.*s", dots, "...");
        d.setCursor(31, 52); d.print(buf);
    } else if (_state == 2) {
        // GO: the whole screen lights up with a burst
        d.fillScreen(SSD1306_WHITE);
        float p = easeOut(Easing::clamp(t / 200.0f, 0, 1));
        for (int i = 0; i < 12; i++) {
            if (i % 6 == 0) continue;   // no rays through the text sides
            float a = i * PI / 6, c = cosf(a), s = sinf(a);
            float r0 = 1.0f + p * 0.25f, r1 = r0 + 0.22f;
            d.drawLine(64 + c * 46 * r0, 32 + s * 25 * r0, 64 + c * 46 * r1, 32 + s * 25 * r1, SSD1306_BLACK);
        }
        d.setTextSize(3);
        d.setTextColor(SSD1306_BLACK);
        d.setCursor(64 - 36 + (int)((t / 40) % 2), 22); d.print("TAP!");
        d.setTextColor(SSD1306_WHITE);
        d.setTextSize(1);
    } else if (_state == 3) {
        snprintf(buf, sizeof buf, "BEST %dms", _bestTime);
        drawGameOver(_dm, rating(_lastTime), _lastTime, buf, _newBest, _stateStartTime, "ms");
    } else if (_state == 4) {
        drawEyes(d, 64, 38, Eyes::DIZZY, 0, 2);
        int y = (int)Easing::lerp(-16, 10, Easing::easeOutBack(prog(_stateStartTime, 300)));
        haloText(_dm, "TOO SOON!", 64 - 54, y, 2);
        if (t > 300 + 550) hint(_dm, "tap retry  \x1B exit", 54);
        else { d.setCursor(19, 54); d.print("wait for flash"); }
    }
    _fx.draw(d);
    _shake.apply(d);
}
