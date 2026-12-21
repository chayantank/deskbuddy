// ============================================================================
// DeskBuddy — Face Renderer: eyes-only expressive face
// Emotion comes from eye size and eyelid shapes; life comes from springs
// (overshoot, squash-and-stretch), saccades, blinks and idle habits.
// ============================================================================
#include "face_renderer.h"
#include "storage.h"
#include "easing.h"
#include <math.h>

// Eye home positions on the 128x64 screen
#define LEFT_EYE_X    38.0f
#define RIGHT_EYE_X   90.0f
#define EYE_Y         32.0f

static const Eye BASE_EYE = {34, 36, 9, 0, 0, 0, 0, 0, EyeShape::NORMAL, false};

// ---------------------------------------------------------------- params ---

FaceParams FaceRenderer::_paramsFor(Expression e) {
    FaceParams p;
    p.l = p.r = BASE_EYE;
    p.bounceAmp = 0; p.bounceHz = 0; p.bounceAlt = false; p.jitter = 0;
    p.blush = p.tear = p.zzz = p.sweat = p.sob = p.shades = false;
    p.mark = 0; p.emit = Particle::NONE; p.emitMs = 0;
    p.canBlink = p.canLook = true;
    Eye &l = p.l, &r = p.r;
    auto both = [&](void (*f)(Eye&)) { f(l); f(r); };

    switch (e) {
        case Expression::NEUTRAL: break;
        case Expression::HAPPY:
            both([](Eye& x) { x.lidBottom = 0.55f; x.dy = -2; x.w = 36; });
            break;
        case Expression::LOVE:
            both([](Eye& x) { x.shape = EyeShape::HEART; x.w = 34; });
            p.bounceAmp = 1.5f; p.bounceHz = 1.2f; p.canBlink = false;
            p.emit = Particle::HEART; p.emitMs = 450;
            break;
        case Expression::SLEEPY:
            both([](Eye& x) { x.lidTop = 0.5f; x.slant = -0.45f; x.dy = 5; x.h = 30; x.w = 36; });
            p.canLook = false;
            break;
        case Expression::SLEEPING:
            both([](Eye& x) { x.h = 3; x.r = 1; x.dy = 6; x.w = 32; });
            p.zzz = true; p.canBlink = p.canLook = false;
            break;
        case Expression::SURPRISED:
            both([](Eye& x) { x.w = 38; x.h = 44; x.r = 15; x.dy = -3; });
            p.canBlink = false; p.mark = '!';
            break;
        case Expression::ANGRY:
            both([](Eye& x) { x.slant = 0.75f; x.lidTop = 0.08f; x.h = 32; x.w = 36; x.dy = 2; });
            p.jitter = 0.6f;
            break;
        case Expression::SAD:
            both([](Eye& x) { x.slant = -0.6f; x.lidTop = 0.12f; x.h = 32; x.dy = 6; });
            break;
        case Expression::CONFUSED:
            l.h = 40; l.dy = -3;
            r.h = 26; r.w = 30; r.lidTop = 0.25f; r.slant = 0.35f; r.dy = 3;
            p.mark = '?';
            break;
        case Expression::EXCITED:
            both([](Eye& x) { x.lidBottom = 0.45f; x.w = 38; x.h = 44; x.r = 14; x.dy = -6; });
            p.bounceAmp = 3; p.bounceHz = 3;
            break;
        case Expression::WINK:
            r.lidBottom = 0.85f; r.h = 30;
            p.canBlink = false;
            break;
        case Expression::DIZZY:
            both([](Eye& x) { x.shape = EyeShape::SPIRAL; });
            p.jitter = 1.0f; p.canBlink = p.canLook = false;
            break;
        case Expression::COOL:
            both([](Eye& x) { x.w = 42; x.h = 17; x.r = 4; x.dx = 4; x.dy = -2; x.slant = 0.2f; });
            p.canLook = false; p.shades = true;
            break;
        case Expression::BLUSHING:
            both([](Eye& x) { x.lidBottom = 0.6f; x.w = 30; x.h = 32; x.dy = 1; });
            p.blush = true;
            break;
        case Expression::SKEPTICAL:
            l.lidTop = 0.5f; l.dy = 2;
            r.h = 40; r.dy = -3;
            break;
        case Expression::STARRY:
            both([](Eye& x) { x.shape = EyeShape::STAR; });
            p.canBlink = false; p.emit = Particle::SPARKLE; p.emitMs = 500;
            break;
        case Expression::PLAYFUL:
            l.lidBottom = 0.85f; l.h = 30;
            r.lidBottom = 0.3f;
            p.bounceAmp = 1.5f; p.bounceHz = 2;
            p.canBlink = false;
            break;
        case Expression::CHILL:
            both([](Eye& x) { x.lidTop = 0.42f; x.w = 38; x.h = 30; x.r = 12; x.dy = 3; x.dx = -3; });
            break;
        case Expression::PARTY:
            both([](Eye& x) { x.lidBottom = 0.5f; x.w = 36; });
            p.bounceAmp = 4; p.bounceHz = 2.5f; p.bounceAlt = true;
            p.emit = Particle::CONFETTI; p.emitMs = 250;
            break;
        case Expression::GIGGLE:
            both([](Eye& x) { x.lidBottom = 0.5f; x.w = 38; x.h = 20; x.r = 6; x.dy = 2; });   // squeezed giggly slits
            p.bounceAmp = 2; p.bounceHz = 5; p.canBlink = false;
            break;
        case Expression::SQUEEZE:
            both([](Eye& x) { x.shape = EyeShape::CHEVRON; x.w = 22; x.h = 24; });
            p.jitter = 0.4f; p.blush = true; p.canBlink = p.canLook = false;
            break;
        case Expression::SHINY:
            both([](Eye& x) { x.w = 38; x.h = 42; x.r = 16; x.dy = -1; x.shine = true; });
            p.emit = Particle::SPARKLE; p.emitMs = 900;
            break;
        case Expression::SHY:
            both([](Eye& x) { x.w = 30; x.h = 30; x.r = 12; x.dx = -9; x.dy = 6; x.lidTop = 0.15f; x.shine = true; });
            p.blush = true; p.canLook = false;
            break;
        case Expression::PROUD:
            both([](Eye& x) { x.lidBottom = 0.55f; x.lidTop = 0.3f; x.w = 36; x.dy = -5; });   // smug
            p.bounceAmp = 1; p.bounceHz = 1.5f;
            p.emit = Particle::SPARKLE; p.emitMs = 350; p.canLook = false;
            break;
        case Expression::CRYING:
            both([](Eye& x) { x.slant = -0.55f; x.lidTop = 0.1f; x.h = 34; x.w = 32; x.dy = 4; });
            p.sob = true; p.jitter = 0.4f; p.canLook = false;
            break;
        case Expression::SCARED:
            both([](Eye& x) { x.w = 18; x.h = 22; x.r = 9; x.dy = 1; });
            p.jitter = 1.6f; p.sweat = true; p.canLook = false; p.canBlink = false;
            break;
        case Expression::CURIOUS:
            l.w = 36; l.h = 40; l.r = 14; l.dy = -4; l.shine = true;
            r.h = 32; r.lidTop = 0.12f; r.dy = -2;
            p.mark = '?';
            break;
        case Expression::THINKING:
            both([](Eye& x) { x.lidTop = 0.25f; x.slant = -0.1f; x.dx = 7; x.dy = -5; });
            p.mark = '.'; p.canLook = false;
            break;
        case Expression::KISS:
            l.lidBottom = 0.85f; l.h = 30;
            r.shine = true;
            p.blush = true; p.canBlink = false;
            p.emit = Particle::HEART; p.emitMs = 800;
            break;
        case Expression::GRUMPY:
            both([](Eye& x) { x.lidTop = 0.55f; x.dx = -6; x.dy = 2; });
            p.canLook = false;
            break;
        case Expression::CELEBRATE:
            both([](Eye& x) { x.shape = EyeShape::STAR; x.w = 38; });
            p.bounceAmp = 3; p.bounceHz = 2.5f; p.bounceAlt = true; p.canBlink = false;
            p.emit = Particle::CONFETTI; p.emitMs = 200;
            break;
        case Expression::HUMMING:
            both([](Eye& x) { x.lidBottom = 0.8f; x.w = 34; x.h = 32; });   // eyes closed, content
            p.bounceAmp = 1.2f; p.bounceHz = 1; p.bounceAlt = true; p.canLook = false;
            p.emit = Particle::NOTE; p.emitMs = 750;
            break;
        default: break;
    }
    return p;
}

static Eye mixEye(const Eye& a, const Eye& b, float t) {
    Eye e;
    e.w = Easing::lerp(a.w, b.w, t);
    e.h = Easing::lerp(a.h, b.h, t);
    e.r = Easing::lerp(a.r, b.r, t);
    e.dx = Easing::lerp(a.dx, b.dx, t);
    e.dy = Easing::lerp(a.dy, b.dy, t);
    e.lidTop = Easing::lerp(a.lidTop, b.lidTop, t);
    e.slant = Easing::lerp(a.slant, b.slant, t);
    e.lidBottom = Easing::lerp(a.lidBottom, b.lidBottom, t);
    e.shape = t < 0.5f ? a.shape : b.shape;
    e.shine = t < 0.5f ? a.shine : b.shine;
    if (a.shape != b.shape) e.h *= fabsf(1.0f - 2.0f * t);   // eye shuts while the shape swaps
    return e;
}

FaceParams FaceRenderer::_mix(const FaceParams& a, const FaceParams& b, float t) {
    FaceParams p = t < 0.5f ? a : b;   // flags switch halfway
    p.l = mixEye(a.l, b.l, t);
    p.r = mixEye(a.r, b.r, t);
    p.bounceAmp = Easing::lerp(a.bounceAmp, b.bounceAmp, t);
    p.jitter = Easing::lerp(a.jitter, b.jitter, t);
    return p;
}

// ------------------------------------------------------------- lifecycle ---

void FaceRenderer::begin(DisplayManager* dm, Storage* storage) {
    _dm = dm;
    _storage = storage;
    _happiness = _storage ? _storage->getHappiness() : 75;

    unsigned long now = millis();
    _lastActivityTime = _lastUpdate = _lastDecay = now;
    _nextBlinkTime = now + random(BLINK_MIN_INTERVAL_MS, BLINK_MAX_INTERVAL_MS);
    _nextLookTime = now + random(1000, IDLE_LOOK_INTERVAL_MS);
    _nextHabitTime = now + random(15000, 35000);

    _from = _to = _cur = _paramsFor(Expression::NEUTRAL);
    _transProgress = 1.0f;
    updateMood();
}

void FaceRenderer::setHappiness(uint8_t val) {
    _happiness = val > 100 ? 100 : val;
    if (_storage) _storage->setHappiness(_happiness);
    updateMood();
}

// Doesn't change the face by itself: the new mood shows when the current reaction ends.
void FaceRenderer::addHappiness(int delta) {
    int h = constrain((int)_happiness + delta, 0, 100);
    _happiness = (uint8_t)h;
    _moodDirty = true;   // saved by update() at most once a minute (flash wear)
}

// Resting expression for the current mood; happiness also shows through idle smiles.
void FaceRenderer::updateMood() {
    setExpression(_happiness < 30 ? Expression::SAD : Expression::NEUTRAL, 400);
}

const char* FaceRenderer::getExpressionName(Expression expr) const {
    switch (expr) {
        case Expression::NEUTRAL:   return "Neutral";
        case Expression::HAPPY:     return "Happy";
        case Expression::LOVE:      return "Love";
        case Expression::SLEEPY:    return "Sleepy";
        case Expression::SLEEPING:  return "Sleeping";
        case Expression::SURPRISED: return "Surprised";
        case Expression::ANGRY:     return "Angry";
        case Expression::SAD:       return "Sad";
        case Expression::CONFUSED:  return "Confused";
        case Expression::EXCITED:   return "Excited";
        case Expression::WINK:      return "Wink";
        case Expression::DIZZY:     return "Dizzy";
        case Expression::COOL:      return "Cool";
        case Expression::BLUSHING:  return "Blushing";
        case Expression::SKEPTICAL: return "Skeptical";
        case Expression::STARRY:    return "Starry";
        case Expression::PLAYFUL:   return "Playful";
        case Expression::CHILL:     return "Chill";
        case Expression::PARTY:     return "Party";
        case Expression::GIGGLE:    return "Giggle";
        case Expression::SQUEEZE:   return "Squeeze";
        case Expression::SHINY:     return "Shiny";
        case Expression::SHY:       return "Shy";
        case Expression::PROUD:     return "Proud";
        case Expression::CRYING:    return "Crying";
        case Expression::SCARED:    return "Scared";
        case Expression::CURIOUS:   return "Curious";
        case Expression::THINKING:  return "Thinking";
        case Expression::KISS:      return "Kiss";
        case Expression::GRUMPY:    return "Grumpy";
        case Expression::CELEBRATE: return "Celebrate";
        case Expression::HUMMING:   return "Humming";
        default: return "Unknown";
    }
}

void FaceRenderer::setExpression(Expression expr, uint16_t transitionMs) {
    if (expr == _targetExpr) return;
    _from = _cur;
    _to = _paramsFor(expr);
    _targetExpr = expr;
    _transDuration = transitionMs ? transitionMs : 1;
    _transStartTime = millis();
    _transProgress = 0.0f;
    _squashV -= 2.5f;   // kick: stretch tall, then settle with a wobble
}

void FaceRenderer::cycleNextExpression() {
    if (_isIdleSleeping || _isIdleSleepy) { resetIdleTimer(); return; }   // first tap just wakes it
    _lastActivityTime = millis();
    _touchReacting = false;   // a chosen expression stays until something else happens
    int next = ((int)_targetExpr + 1) % (int)Expression::COUNT;
    setExpression((Expression)next, 250);
    _toastStartTime = millis();
    addHappiness(5);
}

void FaceRenderer::_react(Expression e, uint16_t transMs, uint16_t holdMs) {
    setExpression(e, transMs);
    _touchReacting = true;
    _touchReactTime = millis();
    _reactMs = holdMs;
}

// --------------------------------------------------------------- update ---

void FaceRenderer::update() {
    unsigned long now = millis();
    float dt = constrain((now - _lastUpdate) / 1000.0f, 0.0f, 0.05f);
    _lastUpdate = now;
    _phase += dt;

    if (_transProgress < 1.0f) {
        _transProgress = Easing::clamp((float)(now - _transStartTime) / _transDuration, 0.0f, 1.0f);
        _cur = _mix(_from, _to, Easing::easeInOutCubic(_transProgress));
        if (_transProgress >= 1.0f) _currentExpr = _targetExpr;
    }

    // Squash spring: underdamped so the eyes wobble briefly after a change
    _squashV += (-260.0f * _squash - 11.0f * _squashV) * dt;
    _squash += _squashV * dt;

    _updateBlink(now);
    _updateLook(now, dt);
    _updateHabits(now);
    _updateIdleTimeout(now);

    _updateParticles(now, dt);

    // Mood fades slowly without attention, but neglect alone never makes it sad (floor 45)
    if (now - _lastDecay > 1800000UL) { _lastDecay = now; if (_happiness > 45) addHappiness(-1); }
    if (_moodDirty && now - _lastSave > 60000UL) {
        _moodDirty = false; _lastSave = now;
        if (_storage) _storage->setHappiness(_happiness);
    }

    if (_touchReacting && now - _touchReactTime > _reactMs) {
        _touchReacting = false;
        if (_queued != Expression::COUNT) {
            Expression q = _queued;
            _queued = Expression::COUNT;
            _react(q, 250, _queuedMs);
        } else {
            updateMood();
        }
    }
}

void FaceRenderer::_updateBlink(unsigned long now) {
    if (!_cur.canBlink) { _blinking = false; _blinkAmount = 0; return; }
    if (!_blinking && now >= _nextBlinkTime) {
        _blinking = true;
        _blinkStartTime = now;
        _doubleBlink = random(100) < 20;
        // sleepy faces blink slowly
        _blinkLenMs = (_targetExpr == Expression::SLEEPY || _targetExpr == Expression::CHILL) ? 600 : (BLINK_CLOSE_MS + BLINK_OPEN_MS);
    }
    if (!_blinking) { _blinkAmount = 0; return; }
    float t = (float)(now - _blinkStartTime) / _blinkLenMs;
    if (t >= 1.0f) {
        _blinkAmount = 0;
        if (_doubleBlink) { _doubleBlink = false; _blinkStartTime = now + 60; return; }
        _blinking = false;
        _nextBlinkTime = now + random(BLINK_MIN_INTERVAL_MS, BLINK_MAX_INTERVAL_MS);
        return;
    }
    // fast close (first third), slower open
    _blinkAmount = t < 0.35f ? t / 0.35f : 1.0f - (t - 0.35f) / 0.65f;
}

void FaceRenderer::_updateLook(unsigned long now, float dt) {
    if (_habit == Habit::SWEEP) {
        unsigned long t = now - _habitStart;
        if (t < 700)       { _targetLookX = -13; _targetLookY = 0; }
        else if (t < 1500) { _targetLookX = 13;  _targetLookY = 0; }
        else               { _targetLookX = 0;   _targetLookY = 0; _habit = Habit::NONE; }
    } else if (!_cur.canLook) {
        _targetLookX = _targetLookY = 0;
    } else if (now >= _nextLookTime) {
        // saccade: mostly small glances, sometimes back to centre
        if (random(100) < 35) { _targetLookX = 0; _targetLookY = 0; }
        else { _targetLookX = random(-12, 13); _targetLookY = random(-6, 7); }
        _nextLookTime = now + random(1200, 4500);
    }
    // Stiff underdamped spring: quick dart with a small overshoot
    const float k = 320.0f, c = 24.0f;
    _lookVX += (k * (_targetLookX - _lookX) - c * _lookVX) * dt;
    _lookVY += (k * (_targetLookY - _lookY) - c * _lookVY) * dt;
    _lookX += _lookVX * dt;
    _lookY += _lookVY * dt;
}

void FaceRenderer::_updateHabits(unsigned long now) {
    if (now < _nextHabitTime) return;
    _nextHabitTime = now + random(15000, 35000);
    bool resting = !_touchReacting && _transProgress >= 1.0f &&
                   (_targetExpr == Expression::NEUTRAL || _targetExpr == Expression::SAD);
    if (!resting) return;
    if (_targetExpr == Expression::SAD) {   // a lonely pet asks for attention
        if (random(100) < 15) _react(Expression::CRYING, 400, 2500);
        else _habit = Habit::SWEEP, _habitStart = now;
        return;
    }
    int roll = random(100);
    bool happy = _happiness >= 60;
    if (roll < 20)      { _habit = Habit::SWEEP; _habitStart = now; }                 // look around
    else if (roll < 32) { _targetLookX = _targetLookY = 0; _nextLookTime = now + 2000;  // "I love you" slow blink
                          _blinking = true; _blinkStartTime = now + 300; _blinkLenMs = 900; _doubleBlink = false; }
    else if (roll < 42) { _habit = Habit::WIGGLE; _habitStart = now; }                // happy little wiggle
    else if (roll < 52) { _react(Expression::SLEEPY, 500, 900); _squashV -= 3; }      // yawn: stretch, droop
    else if (roll < 58) { _react(Expression::SQUEEZE, 80, 350); _squashV += 5; }      // sneeze
    else if (roll < 70) _react(happy ? Expression::HUMMING : Expression::THINKING, 400, 4000);
    else if (roll < 82) _react(Expression::HAPPY, 300, 1800);
    else if (roll < 90) _react(Expression::CURIOUS, 250, 1800);
    else                _react(Expression::SHINY, 300, 2000);
}

void FaceRenderer::_updateIdleTimeout(unsigned long now) {
    unsigned long idle = now - _lastActivityTime;
    if (idle > _sleepMs && !_isIdleSleeping) {
        _isIdleSleeping = _isIdleSleepy = true;
        _fellAsleepAt = now;
        _touchReacting = false;
        setExpression(Expression::SLEEPING, 1200);
    } else if (idle > _sleepMs / 2 && !_isIdleSleepy) {
        _isIdleSleepy = true;
        _touchReacting = false;
        setExpression(Expression::SLEEPY, 800);
    }
}

void FaceRenderer::resetIdleTimer() {
    _lastActivityTime = millis();
    if (_isIdleSleeping || _isIdleSleepy) {
        bool justDozed = _isIdleSleeping && millis() - _fellAsleepAt < 60000UL;
        bool wasAway = _isIdleSleeping;
        _isIdleSleeping = _isIdleSleepy = false;
        if (justDozed) {                // woken right after dozing off: a bit grumpy
            _react(Expression::SURPRISED, 120, 600);
            _queue(Expression::GRUMPY, 1500);
        } else {                        // slow open, then happy to see you
            _react(Expression::SLEEPY, 300, 600);
            _queue(wasAway ? Expression::LOVE : Expression::HAPPY, 1800);
        }
    }
}

// --------------------------------------------------------------- events ---

// Petting: reactions change with how fast and how often it is tapped
void FaceRenderer::onTouch() {
    unsigned long now = millis();
    if (_isIdleSleeping || _isIdleSleepy) { resetIdleTimer(); _touchCount = 0; return; }
    resetIdleTimer();
    _touchCount = (now - _lastTouchTime < 1500) ? _touchCount + 1 : 1;
    _lastTouchTime = now;

    if (_touchCount >= 15) {        // too much poking: dizzy, then shakes it off
        _touchCount = 0;
        addHappiness(-2);
        _react(Expression::DIZZY, 150, 1500);
        _queue(Expression::PLAYFUL, 1500);
        return;
    }
    addHappiness(3);
    if (_touchCount >= 7)      _react(Expression::SQUEEZE, 120, 1500);
    else if (_touchCount >= 3) _react(Expression::LOVE, 200, 2500);
    else {
        static const Expression pats[] = {Expression::GIGGLE, Expression::HAPPY, Expression::SQUEEZE,
                                          Expression::KISS, Expression::SHINY, Expression::EXCITED};
        _react(pats[random(6)], 150, 1600);
    }
}

void FaceRenderer::onLongTouch() {
    resetIdleTimer();
    addHappiness(10);
    _react(Expression::SHY, 300, 1800);
    _queue(Expression::BLUSHING, 2000);
}

void FaceRenderer::onWifiConnect()  { _react(Expression::EXCITED, 200); }
void FaceRenderer::onWifiFail()     { _react(Expression::CONFUSED, 300); }
void FaceRenderer::onGameOver()     { addHappiness(5); _react(Expression::DIZZY, 200, 1500); _queue(Expression::GIGGLE, 1500); }
void FaceRenderer::onGoodWeather()  { _react(Expression::COOL, 300); }

// -------------------------------------------------------------- drawing ---

void FaceRenderer::render() {
    if (!_dm) return;
    Adafruit_SSD1306& d = _dm->display();
    const FaceParams& p = _cur;

    // Breathing, rhythmic hop and tremble
    float breath = sinf(_phase * 1.8f) * 0.8f;
    float hopL = 0, hopR = 0;
    if (p.bounceAmp > 0.05f) {
        float w = _phase * p.bounceHz * 2.0f * (float)M_PI;
        hopL = -fabsf(sinf(w)) * p.bounceAmp;
        hopR = p.bounceAlt ? -fabsf(cosf(w)) * p.bounceAmp : hopL;
    }
    if (_habit == Habit::WIGGLE) {   // quick alternating hop, ~0.7 s
        unsigned long t = millis() - _habitStart;
        if (t > 700) _habit = Habit::NONE;
        else { float w = t * 0.025f; hopL += -fabsf(sinf(w)) * 2.5f; hopR += -fabsf(cosf(w)) * 2.5f; }
    }
    float jx = p.jitter > 0 ? random(-10, 11) / 10.0f * p.jitter : 0;
    float jy = p.jitter > 0 ? random(-10, 11) / 10.0f * p.jitter : 0;

    // Perspective: the eye on the side being looked at grows a little
    float persp = _lookX / 13.0f * 0.07f;
    Eye l = p.l, r = p.r;
    // Finger resting on the pad: cheeks rise, the longer the happier (closed, content eyes)
    if (_petHoldMs > 150 && l.shape == EyeShape::NORMAL && r.shape == EyeShape::NORMAL) {
        float melt = fminf(0.65f, (_petHoldMs - 150) / 900.0f * 0.65f);
        l.lidBottom = fmaxf(l.lidBottom, melt); r.lidBottom = fmaxf(r.lidBottom, melt);
    }
    l.h *= 1.0f - persp; r.h *= 1.0f + persp;

    float lx = LEFT_EYE_X + l.dx + _lookX + jx, ly = EYE_Y + l.dy + _lookY + hopL + jy;
    float rx = RIGHT_EYE_X + r.dx + _lookX + jx, ry = EYE_Y + r.dy + _lookY + hopR + jy;
    l.h += breath; r.h += breath;

    _drawEye(lx, ly, l, _blinkAmount, _squash);
    _drawEye(rx, ry, r, _targetExpr == Expression::WINK ? 0 : _blinkAmount, _squash);
    if (p.shades)   // bridge between the eyes turns flat eyes into sunglasses
        d.fillRect((int)(lx + l.w / 2) - 1, (int)(ly - l.h / 2) + 2, (int)(rx - lx - l.w) + 2, 3, SSD1306_WHITE);
    _applyStyle();
    _drawExtras(lx, ly + l.h / 2, rx, ry + r.h / 2);
    if (p.emit != Particle::NONE && millis() >= _nextEmit) {
        _nextEmit = millis() + p.emitMs;
        _spawn(p.emit, lx, rx);
    }
    _drawParticles();
    if (p.mark) _drawMark();

    // Name banner when cycling expressions by tap
    if (millis() - _toastStartTime < 1200) {
        int tw = 80, tx = (SCREEN_W - tw) / 2;
        d.fillRect(tx, 1, tw, 11, SSD1306_BLACK);
        d.drawRoundRect(tx, 1, tw, 11, 3, SSD1306_WHITE);
        _dm->drawCenteredText(getExpressionName(_targetExpr), 3, 1);
    }
}

void FaceRenderer::_drawEye(float cx, float cy, const Eye& e, float blink, float sq) {
    Adafruit_SSD1306& d = _dm->display();
    switch (e.shape) {
        case EyeShape::HEART:  _drawHeart(cx, cy, e.w * 0.5f * (1.0f + 0.08f * fmaxf(0, sinf(_phase * 7.0f)))); return;
        case EyeShape::STAR:   _drawStar(cx, cy, e.w * 0.5f * (0.9f + 0.12f * sinf(_phase * 5.0f + cx))); return;
        case EyeShape::SPIRAL: _drawSpiral(cx, cy, e.w * 0.45f, _phase * (cx < 64 ? 6.0f : -6.0f)); return;
        case EyeShape::CHEVRON: _drawChevron(cx, cy, e.w, e.h, cx < SCREEN_W / 2); return;
        default: break;
    }

    // squash-and-stretch keeps area roughly constant; blinking squashes flat and a bit wider
    float w = e.w * (1.0f + sq * 0.12f + blink * 0.12f);
    float h = e.h * (1.0f - sq * 0.12f) * (1.0f - blink);
    if (h < 3.0f) {   // shut: a short rounded bar
        d.fillRoundRect((int)(cx - w / 2), (int)(cy - 1), (int)w, 3, 1, SSD1306_WHITE);
        return;
    }
    int x0 = (int)(cx - w / 2), y0 = (int)(cy - h / 2), iw = (int)w, ih = (int)h;
    int rad = (int)fminf(e.r, fminf(w, h) / 2 - 1);
    if (_eyeStyle == EyeStyle::VECTOR_SQUARE) rad = min(rad, 3);
    d.fillRoundRect(x0, y0, iw, ih, max(rad, 1), SSD1306_WHITE);

    // Upper lid: flat part, then the slanted part
    int lid = (int)(e.lidTop * h);
    if (lid > 0) d.fillRect(x0 - 1, y0 - 1, iw + 2, lid + 1, SSD1306_BLACK);
    if (fabsf(e.slant) > 0.02f) {
        bool isLeft = cx < SCREEN_W / 2;
        bool innerDown = e.slant > 0;
        int lowX = (isLeft == innerDown) ? x0 + iw + 1 : x0 - 1;   // inner side of the left eye is its right edge
        int drop = (int)(fabsf(e.slant) * h * 0.6f);
        d.fillTriangle(x0 - 1, y0 + lid - 1, x0 + iw + 1, y0 + lid - 1, lowX, y0 + lid + drop, SSD1306_BLACK);
    }
    // Cheek: a rounded black shape pushing up from below makes the happy arch
    if (e.lidBottom > 0.02f) {
        int top = y0 + (int)(ih * (1.0f - e.lidBottom));
        int cw = iw + 6;
        d.fillRoundRect(x0 - 3, top, cw, ih, min(cw / 2, ih / 2), SSD1306_BLACK);
    }
    // Catchlights: a big and a small black dot, drawn after the lids so they sit in what's left
    if (e.shine && ih > 12)   // one small catchlight, top-left (bigger ones read as pupils)
        d.fillCircle(x0 + (int)(w * 0.3f), y0 + (int)(ih * 0.28f), max(2, (int)(w * 0.08f)), SSD1306_BLACK);
}

void FaceRenderer::_drawHeart(float cx, float cy, float s) {
    Adafruit_SSD1306& d = _dm->display();
    int r = (int)(s * 0.55f);
    d.fillCircle((int)(cx - s * 0.48f), (int)(cy - s * 0.25f), r, SSD1306_WHITE);
    d.fillCircle((int)(cx + s * 0.48f), (int)(cy - s * 0.25f), r, SSD1306_WHITE);
    d.fillTriangle((int)(cx - s * 1.02f), (int)(cy - s * 0.1f), (int)(cx + s * 1.02f), (int)(cy - s * 0.1f),
                   (int)cx, (int)(cy + s * 0.95f), SSD1306_WHITE);
}

void FaceRenderer::_drawStar(float cx, float cy, float s) {
    Adafruit_SSD1306& d = _dm->display();
    int L = (int)(s * 1.05f), t = max(3, (int)(s * 0.32f));
    int x = (int)cx, y = (int)cy;
    d.fillTriangle(x, y - L, x - t, y, x + t, y, SSD1306_WHITE);
    d.fillTriangle(x, y + L, x - t, y, x + t, y, SSD1306_WHITE);
    d.fillTriangle(x - L, y, x, y - t, x, y + t, SSD1306_WHITE);
    d.fillTriangle(x + L, y, x, y - t, x, y + t, SSD1306_WHITE);
    d.fillCircle(x, y, t + 1, SSD1306_WHITE);
}

void FaceRenderer::_drawSpiral(float cx, float cy, float s, float spin) {
    Adafruit_SSD1306& d = _dm->display();
    float px = cx, py = cy;
    for (float a = 0.25f; a < 4.0f * (float)M_PI; a += 0.25f) {
        float rr = a / (4.0f * (float)M_PI) * s;
        float x = cx + cosf(a + spin) * rr, y = cy + sinf(a + spin) * rr;
        d.drawLine((int)px, (int)py, (int)x, (int)y, SSD1306_WHITE);
        d.drawLine((int)px + 1, (int)py, (int)x + 1, (int)y, SSD1306_WHITE);
        px = x; py = y;
    }
}

// Eye styles are post-processes on the drawn eyes, so every expression works in every style.
void FaceRenderer::_applyStyle() {
    uint8_t* buf = _dm->display().getBuffer();
    const int W = SCREEN_W, PAGES = SCREEN_H / 8;
    if (_eyeStyle == EyeStyle::NEON_OUTLINE) {
        // keep only edge pixels: clear any lit pixel whose 4 neighbours are lit
        static uint8_t src[SCREEN_W * SCREEN_H / 8];
        memcpy(src, buf, sizeof(src));
        auto lit = [&](int x, int y) {
            return x >= 0 && x < W && y >= 0 && y < SCREEN_H && ((src[x + (y >> 3) * W] >> (y & 7)) & 1);
        };
        for (int y = 0; y < SCREEN_H; y++)
            for (int x = 0; x < W; x++)
                if (lit(x, y) && lit(x - 1, y) && lit(x + 1, y) && lit(x, y - 1) && lit(x, y + 1) &&
                    lit(x - 2, y) && lit(x + 2, y) && lit(x, y - 2) && lit(x, y + 2))   // 2 px thick outline
                    buf[x + (y >> 3) * W] &= ~(1 << (y & 7));
    } else if (_eyeStyle == EyeStyle::CYBER_DOT) {
        // LED-matrix look: light only every other pixel in both directions
        for (int pg = 0; pg < PAGES; pg++)
            for (int x = 0; x < W; x++)
                buf[x + pg * W] &= (x & 1) ? 0x00 : 0x55;
    }
}

void FaceRenderer::_drawExtras(float lx, float lBottom, float rx, float rBottom) {
    Adafruit_SSD1306& d = _dm->display();
    const FaceParams& p = _cur;

    if (p.blush) {   // three short strokes under each eye
        for (int s = 0; s < 2; s++) {
            // under the cheek cut when there is one, otherwise just below the eye
            const Eye& e = s ? p.r : p.l;
            int by = (int)(s ? rBottom : lBottom) + (e.lidBottom > 0.02f ? -6 : 3);
            int bx = (int)(s ? rx : lx) - 8;
            for (int i = 0; i < 3; i++)
                d.drawLine(bx + i * 6, by + 4, bx + i * 6 + 3, by, SSD1306_WHITE);
        }
    }
    // Tears fall from the outer corners; sobbing = both eyes, faster
    for (int s = 0; s < (p.sob ? 2 : (p.tear ? 1 : 0)); s++) {
        float period = p.sob ? 0.9f : 1.6f;
        float t = fmodf(_phase + s * 0.45f, period) / period;
        float bottom = s ? rBottom : lBottom;
        float start = bottom - 4;   // wells up at the lower corner of the eye
        int tx = s ? (int)rx + 12 : (int)lx - 12, ty = (int)(start + t * (SCREEN_H + 4 - start));
        d.fillCircle(tx, ty, 3, SSD1306_WHITE);
        d.fillTriangle(tx - 3, ty - 1, tx + 3, ty - 1, tx, ty - 7, SSD1306_WHITE);
    }
    if (p.sweat) {
        int sx = (int)rx + 20, sy = 10 + (int)(fmodf(_phase, 2.0f) * 3);
        d.fillCircle(sx, sy + 3, 2, SSD1306_WHITE);
        d.fillTriangle(sx - 2, sy + 2, sx + 2, sy + 2, sx, sy - 2, SSD1306_WHITE);
    }
    if (p.zzz) {   // three z's drifting up to the right
        d.setTextColor(SSD1306_WHITE);
        for (int i = 0; i < 3; i++) {
            float t = fmodf(_phase * 0.4f + i / 3.0f, 1.0f);
            d.setTextSize(t > 0.5f ? 2 : 1);
            d.setCursor(88 + i * 9 + (int)(t * 10), 30 - (int)(t * 28));
            d.print('z');
        }
        d.setTextSize(1);
    }
}

void FaceRenderer::_drawChevron(float cx, float cy, float w, float h, bool pointRight) {
    // ">" for the left eye and "<" for the right: squeezed-shut cute eyes
    Adafruit_SSD1306& d = _dm->display();
    int ox = (int)(pointRight ? cx - w / 2 : cx + w / 2), tx = (int)(pointRight ? cx + w / 2 : cx - w / 2);
    int top = (int)(cy - h / 2), bot = (int)(cy + h / 2), mid = (int)cy;
    for (int o = -2; o <= 1; o++) {
        d.drawLine(ox, top + o, tx, mid + o, SSD1306_WHITE);
        d.drawLine(ox, bot + o, tx, mid + o, SSD1306_WHITE);
    }
}

// ------------------------------------------------------------ particles ---

void FaceRenderer::_spawn(Particle t, float lx, float rx) {
    for (auto& q : _parts) {
        if (q.type != Particle::NONE) continue;
        q.type = t; q.age = 0;
        switch (t) {
            case Particle::HEART:     // float up from between the eyes
                q.x = random(60, 69); q.y = 50; q.vx = random(-8, 9); q.vy = -22; q.life = 1800; break;
            case Particle::NOTE:      // drift up and away on the right
                q.x = random(104, 116); q.y = 40; q.vx = 6; q.vy = -14; q.life = 2200; break;
            case Particle::SPARKLE:   // twinkle beside an eye
                q.x = random(2) ? lx - random(20, 26) : rx + random(20, 26);
                q.y = random(8, 56); q.vx = q.vy = 0; q.life = 600; break;
            case Particle::CONFETTI:  // fall from the top
                q.x = random(0, SCREEN_W); q.y = -2; q.vx = random(-10, 11); q.vy = random(28, 48); q.life = 2500; break;
            default: break;
        }
        return;
    }
}

void FaceRenderer::_updateParticles(unsigned long now, float dt) {
    (void)now;
    for (auto& q : _parts) {
        if (q.type == Particle::NONE) continue;
        q.age += (uint16_t)(dt * 1000);
        if (q.type == Particle::HEART) q.vx = sinf(q.age * 0.006f + q.x) * 10;   // sway
        q.x += q.vx * dt; q.y += q.vy * dt;
        if (q.age >= q.life || q.y > SCREEN_H + 2 || q.y < -8) q.type = Particle::NONE;
    }
}

static const uint8_t HEART_BMP[] PROGMEM = {0x6C, 0xFE, 0xFE, 0x7C, 0x38, 0x10};
static const uint8_t NOTE_BMP[]  PROGMEM = {0x18, 0x14, 0x12, 0x10, 0x70, 0xF0, 0x60};

void FaceRenderer::_drawParticles() {
    Adafruit_SSD1306& d = _dm->display();
    for (auto& q : _parts) {
        int x = (int)q.x, y = (int)q.y;
        switch (q.type) {
            case Particle::HEART: d.drawBitmap(x - 3, y - 3, HEART_BMP, 7, 6, SSD1306_WHITE); break;
            case Particle::NOTE:  d.drawBitmap(x - 3, y - 3, NOTE_BMP, 5, 7, SSD1306_WHITE); break;
            case Particle::SPARKLE: {
                float t = (float)q.age / q.life;
                int s = (int)(sinf(t * (float)M_PI) * 4 + 0.5f);   // grow then shrink
                d.drawFastHLine(x - s, y, 2 * s + 1, SSD1306_WHITE);
                d.drawFastVLine(x, y - s, 2 * s + 1, SSD1306_WHITE);
                break;
            }
            case Particle::CONFETTI:
                if ((q.age / 150) & 1) d.fillRect(x - 1, y - 1, 3, 3, SSD1306_WHITE);   // flutter: square / flat
                else d.fillRect(x - 2, y, 4, 2, SSD1306_WHITE);
                break;
            default: break;
        }
    }
}

void FaceRenderer::_drawMark() {
    Adafruit_SSD1306& d = _dm->display();
    char m = _cur.mark;
    if (m == '.') {   // thinking dots appear one by one
        int n = (int)(_phase * 2.5f) % 4;
        for (int i = 0; i < n; i++) d.fillCircle(104 + i * 7, 8, 2, SSD1306_WHITE);
        return;
    }
    d.setTextColor(SSD1306_WHITE);
    d.setTextSize(2);
    d.setCursor(114, 2 + (int)(sinf(_phase * 4) * 2));
    d.print(m);
    d.setTextSize(1);
}
