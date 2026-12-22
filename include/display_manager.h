#pragma once
// ============================================================================
// DeskBuddy — Display Manager
// ============================================================================
#include <Adafruit_SSD1306.h>
#include <Adafruit_GFX.h>
#include "config.h"

enum class Transition {
    NONE,
    SLIDE_LEFT,
    SLIDE_RIGHT,
    SLIDE_UP,
    IRIS,   // new screen opens from the centre in a growing circle
    FADE    // kept for callers: drawn as IRIS (random-noise fades looked messy on 1-bit)
};

// Corner icon showing what letting go will do (see touch_input.h)
enum class HoldIcon { RING, CHECK, BACK, CANCEL, HEART };

class DisplayManager {
public:
    bool begin();
    void clear();
    void show();
    void setBrightness(uint8_t level); // 0-3 (25%, 50%, 75%, 100%)
    void setFlip(bool flipped);
    
    // Frame rate control
    void beginFrame();
    bool endFrame(); // returns true if frame was shown (enough time passed)
    uint16_t getFPS() const { return _measuredFPS; }
    
    // Transition effects
    void startTransition(Transition type, uint16_t durationMs = 300);
    bool isTransitioning() const { return _transActive; }
    void captureScreen(); // use the last shown frame as the "from" screen (startTransition does this too)
    
    // Drawing helpers
    void drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t pct);
    void drawCenteredText(const char* text, int16_t y, uint8_t textSize = 1);
    // Size-1 text where '\xFB' and '\x1B' draw mini copies of the corner hold icons (check, back)
    int iconTextWidth(const char* text);
    void printIconText(int16_t x, int16_t y, const char* text, uint16_t color = SSD1306_WHITE);
    void drawScrollingText(const char* text, int16_t y, int16_t &scrollX, uint8_t textSize = 1);
    void drawRoundedBox(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, bool filled = false);
    void drawDottedLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
    void drawBatteryIcon(int16_t x, int16_t y, uint8_t pct);
    void drawWifiStrength(int16_t x, int16_t y, int8_t rssi);
    // Bitmap scaled about its centre (cx, cy), nearest-neighbour: crisp at 2x, fine while moving
    void drawBitmapScaled(int16_t cx, int16_t cy, const uint8_t* bmp, int16_t w, int16_t h, float scale,
                          uint16_t color = SSD1306_WHITE);
    // Four-point twinkle, size 0 (dot) .. 3
    void drawSparkle(int16_t x, int16_t y, uint8_t size, uint16_t color = SSD1306_WHITE);
    // The pet's eyes in miniature (12 x 8 + gap), centred on cx, top at y. Blinks and glances
    // around on its own from millis(); look (-2..2, -1..1) aims them, open 0..1 squints, happy = ^ ^
    void drawMiniEyes(int16_t cx, int16_t y, int8_t lookX = 0, int8_t lookY = 0, float open = 1.0f,
                      bool happy = false);
    // Corner hold icon at (119, 8); p = ring progress 0..1. Pops a little whenever the icon changes.
    void drawHoldIcon(HoldIcon icon, float p);
    // Animated boot logo; draw the frame for ms since boot start (done at BOOT_LOGO_MS)
    static const uint16_t BOOT_LOGO_MS = 1700;
    void drawBootLogo(unsigned long ms);
    
    // Direct access to Adafruit display for custom drawing
    Adafruit_SSD1306& display() { return _display; }
    
private:
    Adafruit_SSD1306 _display{SCREEN_W, SCREEN_H, &Wire, OLED_RESET};
    
    // Frame timing
    unsigned long _lastFrameTime = 0;
    unsigned long _frameCount = 0;
    unsigned long _fpsTimer = 0;
    uint16_t _measuredFPS = 0;
    
    // Transition state
    bool _transActive = false;
    Transition _transType = Transition::NONE;
    unsigned long _transStart = 0;
    uint16_t _transDuration = 300;
    uint8_t _transFromBuf[SCREEN_W * SCREEN_H / 8];
    uint8_t _lastFrame[SCREEN_W * SCREEN_H / 8];   // what is on the glass now (the buffer is cleared mid-loop)
    
    void _renderTransition();

    HoldIcon _holdIcon = HoldIcon::CANCEL;
    unsigned long _holdChanged = 0, _holdSeen = 0;
};
