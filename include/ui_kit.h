#pragma once
// ============================================================================
// DeskBuddy — shared widgets for the app screens (header, page dots, rolling
// numbers, loader, sparkles). Everything animates from millis(), no per-frame state.
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"

namespace UI {

// 0..1 ease-out of the time since t0 (1 once dur has passed)
float ease(unsigned long t0, uint16_t dur = 260);
// Entrance: rows rise into place one after another; add the result to a row's y
int rise(unsigned long t0, int row, int dist = 8);

// A value that glides to its target (ease-out-back = a small springy overshoot)
struct Tween {
    float from = 0, to = 0;
    unsigned long t0 = 0;
    uint16_t dur = 280;
    bool spring = true;
    void snap(float v) { from = to = v; t0 = 0; }
    void set(float v);
    float get() const;
};

// Title pill on the left, small status on the right, a hairline joining them (content starts at y 13).
// Clears its band first, so content sliding under it is clipped. rightW: room to keep free on
// the right for a status the caller draws itself (used when right is null).
void header(DisplayManager* dm, const char* title, const char* right = nullptr, unsigned long enterAt = 0, int rightW = 0);
// Page dots on the bottom row; the active pill slides (pos may be fractional). Clears y 59..63.
void pageDots(Adafruit_SSD1306& d, int n, float pos, int cx = SCREEN_W / 2);

// Text whose changed characters roll like an odometer (old out, new in) for ~300 ms
struct Roll {
    char cur[14] = "", prev[14] = "";
    unsigned long t0 = 0;
    void set(const char* s);
    // up: new characters come from below (counting up); false = from above (counting down)
    void draw(Adafruit_SSD1306& d, int x, int y, uint8_t size, bool up = true, uint16_t color = SSD1306_WHITE) const;
    int width(uint8_t size) const { return strlen(cur) * 6 * size; }
};

void loader(Adafruit_SSD1306& d, int cx, int cy);                    // three dots in a wave
void sparkle(Adafruit_SSD1306& d, int x, int y, int r, uint16_t c = SSD1306_WHITE);   // 4-point star
void rupee(Adafruit_SSD1306& d, int x, int y, uint8_t size, uint16_t c = SSD1306_WHITE);  // ₹ in a 6x8 cell
void bar(Adafruit_SSD1306& d, int x, int y, int w, int h, float pct);  // rounded track + fill
int  textW(const char* s, uint8_t size = 1);
void textRight(Adafruit_SSD1306& d, int xRight, int y, const char* s, uint8_t size = 1);

}  // namespace UI
