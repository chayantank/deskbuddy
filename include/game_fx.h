#pragma once
// ============================================================================
// DeskBuddy — shared game juice: particles, screen shake, score pops,
// mini pet eyes, sparkles, Ready and Game Over overlays
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"

namespace GameFx {

// ---- Particles: dust, sparks, feathers, debris ----
enum class PKind : uint8_t { DOT, SPARK, PLUS };
struct Particles {
    struct P { float x, y, vx, vy; uint8_t life, maxLife; PKind kind; };
    static const int N = 28;
    P p[N];
    int n = 0;
    void clear() { n = 0; }
    void add(float x, float y, float vx, float vy, uint8_t life, PKind k = PKind::DOT);
    // n particles flying out of (x,y); spread = speed, up = extra upward push
    void burst(float x, float y, int count, float speed, PKind k, float up = 0);
    void update(float gravity = 0.15f);   // once per frame
    void draw(Adafruit_SSD1306& d, int dy = 0) const;
};

// ---- Screen shake: shifts the finished frame by a few px for a moment ----
struct Shake {
    unsigned long start = 0;
    uint16_t ms = 0;
    uint8_t amp = 0;
    void kick(uint8_t a, uint16_t dur) { start = millis(); ms = dur; amp = a; }
    void apply(Adafruit_SSD1306& d) const;   // call last in render()
};

// ---- Floating "+1" / "PERFECT" popups ----
struct Pops {
    struct Pop { int16_t x, y; unsigned long t0; char txt[10]; };
    static const int N = 3;
    Pop p[N];
    int next = 0;
    void clear() { for (auto& q : p) q.t0 = 0; }
    void show(int x, int y, const char* txt);
    void draw(DisplayManager* dm) const;   // rise + fade over 700 ms
};

// ---- Mini pet eyes: the buddy watching the game ----
enum class Eyes : uint8_t { LOOK, HAPPY, WORRIED, DIZZY, STARS, SHUT };
// cx,cy = centre between the eyes; look = -1..1 sideways glance; s = scale 1 or 2
void drawEyes(Adafruit_SSD1306& d, int cx, int cy, Eyes mood, float look = 0, int s = 1);

// Pixel art from strings: '#' = lit pixel, anything else = transparent
void art(Adafruit_SSD1306& d, int x, int y, const char* const* rows, int h, uint16_t c = SSD1306_WHITE);

// 4-point twinkle; phase 0..1 grows then shrinks
void sparkle(Adafruit_SSD1306& d, int x, int y, float phase, uint16_t c = SSD1306_WHITE);

// Checkerboard-dims everything drawn so far (overlays stand out over a frozen game)
void dim(Adafruit_SSD1306& d);

// Text with a black halo so it reads over a busy scene (size 1 understands the icon chars)
void haloText(DisplayManager* dm, const char* txt, int x, int y, int size = 1);

// Black rounded strip + centred icon hint, e.g. "tap start  \x1B exit"
void hint(DisplayManager* dm, const char* txt, int y);

// Cubic ease-out (fast start, gentle landing)
inline float easeOut(float t) { float u = 1 - t; return 1 - u * u * u; }

// Eased 0..1 progress since t0 over ms
float prog(unsigned long t0, uint16_t ms);

// Ready overlay: title pill drops in, best score, pulsing "tap start" hint
void drawReady(DisplayManager* dm, const char* title, const char* bestTxt, unsigned long t0, int titleY = 6, int hintY = 54);

// Game Over panel: slides in, score counts up, NEW BEST pill with sparkles + cheering eyes.
// scoreTxt is printed with %d of the counted value unless unit is set (e.g. "ms").
void drawGameOver(DisplayManager* dm, const char* title, int score, const char* bestTxt,
                  bool newBest, unsigned long t0, const char* unit = nullptr);

// True once the Game Over panel has settled; taps before that are ignored (no accidental retry)
inline bool overReady(unsigned long t0) { return millis() - t0 > 300; }

} // namespace GameFx
