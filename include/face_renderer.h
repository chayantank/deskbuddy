#pragma once
// ============================================================================
// DeskBuddy — Face Renderer (Procedural Expressive Face Engine)
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"

class Storage;

enum class EyeStyle {
    CLASSIC_OVAL,
    VECTOR_SQUARE,
    NEON_OUTLINE,
    CYBER_DOT,
    COUNT
};

// Expression types
enum class Expression {
    NEUTRAL,
    HAPPY,
    LOVE,
    SLEEPY,
    SLEEPING,
    SURPRISED,
    ANGRY,
    SAD,
    CONFUSED,
    EXCITED,
    WINK,
    DIZZY,
    COOL,
    BLUSHING,
    SKEPTICAL,
    STARRY,
    PLAYFUL,
    CHILL,
    PARTY,
    // v2 cute set
    GIGGLE,
    SQUEEZE,     // >_<
    SHINY,       // big sparkly eyes
    SHY,
    PROUD,
    CRYING,
    SCARED,
    CURIOUS,
    THINKING,
    KISS,
    GRUMPY,
    CELEBRATE,
    HUMMING,
    COUNT  // total number of expressions
};

// One eye, eyes-only face. Emotion comes from size and eyelids, not pupils or a mouth.
enum class EyeShape : uint8_t { NORMAL, HEART, STAR, SPIRAL, CHEVRON };
enum class Particle : uint8_t { NONE, HEART, NOTE, SPARKLE, CONFETTI };

struct Eye {
    float w, h, r;        // size and corner radius (px)
    float dx, dy;         // offset from the eye's home position (px)
    float lidTop;         // 0..1 flat upper lid (tired, unimpressed)
    float slant;          // -1..1 angled upper lid: + inner corner down (angry), - outer down (sad)
    float lidBottom;      // 0..1 cheek pushing up from below (happy arch)
    EyeShape shape;
    bool shine;           // anime-style catchlights
};

struct FaceParams {
    Eye l, r;
    float bounceAmp;      // px of rhythmic hop
    float bounceHz;
    bool bounceAlt;       // eyes hop out of phase
    float jitter;         // px of tremble
    bool blush, tear, zzz, sweat, sob, shades;
    char mark;            // '?', '!', '.' (thinking dots) or 0
    Particle emit;        // particles this face gives off
    uint16_t emitMs;
    bool canBlink, canLook;
};

class FaceRenderer {
public:
    void begin(DisplayManager* dm, Storage* storage = nullptr);
    void update();         // call every frame
    void render();         // draw current face state
    
    // Expression & Style control
    void setExpression(Expression expr, uint16_t transitionMs = EXPRESSION_TRANSITION_MS);
    void cycleNextExpression();
    Expression getExpression() const { return _targetExpr; }
    const char* getExpressionName(Expression expr) const;
    
    void setEyeStyle(EyeStyle style) { _eyeStyle = style; }
    EyeStyle getEyeStyle() const { return _eyeStyle; }
    
    // Emotional Mood System
    uint8_t getHappiness() const { return _happiness; }
    void setHappiness(uint8_t val);
    void addHappiness(int delta);
    void updateMood();
    
    // External triggers
    void onTouch();        // react to touch
    void onLongTouch();    // react to sustained touch
    void onWifiConnect();  // excited expression
    void onWifiFail();     // confused expression
    void onGameOver();     // dizzy expression
    void onGoodWeather();  // cool expression
    
    // Finger resting on the pad (ms, 0 = not touching): eyes melt happily
    void setPetHold(unsigned long ms) { _petHoldMs = ms; }
    void setSleepTimeout(uint32_t ms) { _sleepMs = ms; }

    // Idle management
    void resetIdleTimer();
    bool isSleeping() const { return _currentExpr == Expression::SLEEPING; }
    
private:
    DisplayManager* _dm = nullptr;
    Storage* _storage = nullptr;
    uint8_t _happiness = 75;
    
    // Current and target state
    EyeStyle _eyeStyle = EyeStyle::CLASSIC_OVAL;
    Expression _currentExpr = Expression::NEUTRAL;
    Expression _targetExpr = Expression::NEUTRAL;

    // Expression blend: _cur = mix(_from, _to, eased t)
    FaceParams _from, _to, _cur;
    float _transProgress = 1.0f;
    uint16_t _transDuration = 300;
    unsigned long _transStartTime = 0;
    unsigned long _toastStartTime = 0;
    unsigned long _lastUpdate = 0;

    // Springs (position + velocity) give overshoot and squash-and-stretch
    float _lookX = 0, _lookY = 0, _lookVX = 0, _lookVY = 0;
    float _targetLookX = 0, _targetLookY = 0;
    float _squash = 0, _squashV = 0;
    unsigned long _nextLookTime = 0;

    // Blink
    unsigned long _nextBlinkTime = 0;
    unsigned long _blinkStartTime = 0;
    bool _blinking = false;
    bool _doubleBlink = false;
    uint16_t _blinkLenMs = 0;
    float _blinkAmount = 0;          // 0 open .. 1 shut

    // Idle habits (glance sweep, mood flashes, slow blinks)
    enum class Habit : uint8_t { NONE, SWEEP, WIGGLE };
    Habit _habit = Habit::NONE;
    unsigned long _habitStart = 0;
    unsigned long _nextHabitTime = 0;

    // Idle timeout
    unsigned long _lastActivityTime = 0;
    bool _isIdleSleepy = false;
    bool _isIdleSleeping = false;

    float _phase = 0;                // seconds, drives breathing/bounce/spin

    // Touch / event reaction: return to resting mood after a while
    unsigned long _touchReactTime = 0;
    bool _touchReacting = false;
    uint16_t _reactMs = 2000;
    int _touchCount = 0;
    unsigned long _lastTouchTime = 0;

    // One queued follow-up reaction (e.g. startled -> grumpy)
    Expression _queued = Expression::COUNT;
    uint16_t _queuedMs = 0;
    unsigned long _lastDecay = 0;
    unsigned long _petHoldMs = 0;
    uint32_t _sleepMs = 120000;          // Settings > Sleep in (sleepy at half of it)
    unsigned long _fellAsleepAt = 0;
    bool _moodDirty = false;             // happiness saved at most once a minute
    unsigned long _lastSave = 0;

    struct Part { float x, y, vx, vy; uint16_t age, life; Particle type; };
    static const int MAX_PARTS = 10;
    Part _parts[MAX_PARTS] = {};
    unsigned long _nextEmit = 0;

    void _react(Expression e, uint16_t transMs, uint16_t holdMs = 2000);
    void _queue(Expression e, uint16_t holdMs) { _queued = e; _queuedMs = holdMs; }
    void _spawn(Particle t, float lx, float rx);
    void _updateParticles(unsigned long now, float dt);
    void _drawParticles();
    void _drawMark();
    static FaceParams _paramsFor(Expression e);
    static FaceParams _mix(const FaceParams& a, const FaceParams& b, float t);
    void _updateBlink(unsigned long now);
    void _updateLook(unsigned long now, float dt);
    void _updateHabits(unsigned long now);
    void _updateIdleTimeout(unsigned long now);

    void _drawEye(float cx, float cy, const Eye& e, float blink, float sq);
    void _drawHeart(float cx, float cy, float s);
    void _drawStar(float cx, float cy, float s);
    void _drawSpiral(float cx, float cy, float s, float spin);
    void _drawChevron(float cx, float cy, float w, float h, bool pointRight);
    void _applyStyle();
    void _drawExtras(float lx, float ly, float rx, float ry);
};
