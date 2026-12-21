#pragma once
// Fake SSD1306: same page-ordered buffer as the real driver, display() hands the frame to the harness
#include <Adafruit_GFX.h>
#include <Wire.h>
#define SSD1306_WHITE 1
#define SSD1306_BLACK 0
#define SSD1306_INVERSE 2
#define WHITE 1
#define BLACK 0
#define SSD1306_SWITCHCAPVCC 0x02
#define SSD1306_SETCONTRAST 0x81
#define SSD1306_SEGREMAP 0xA0
#define SSD1306_COMSCANINC 0xC0
#define SSD1306_COMSCANDEC 0xC8
extern void (*g_onDisplay)(const uint8_t* buf);
class Adafruit_SSD1306 : public Adafruit_GFX {
public:
    Adafruit_SSD1306(uint8_t w, uint8_t h, TwoWire*, int8_t) : Adafruit_GFX(w, h) { memset(buf, 0, sizeof buf); }
    bool begin(uint8_t = 0, uint8_t = 0) { return true; }
    void clearDisplay() { memset(buf, 0, sizeof buf); }
    void display() { if (g_onDisplay) g_onDisplay(buf); }
    void ssd1306_command(uint8_t) {}
    void invertDisplay(bool) {}
    void dim(bool) {}
    uint8_t* getBuffer() { return buf; }
    bool getPixel(int16_t x, int16_t y) { return x >= 0 && x < 128 && y >= 0 && y < 64 && (buf[x + (y / 8) * 128] >> (y & 7)) & 1; }
    void drawPixel(int16_t x, int16_t y, uint16_t c) override {
        if (x < 0 || x >= 128 || y < 0 || y >= 64) return;
        uint8_t& b = buf[x + (y / 8) * 128]; uint8_t m = 1 << (y & 7);
        if (c == 1) b |= m; else if (c == 0) b &= ~m; else b ^= m;
    }
private:
    uint8_t buf[128 * 64 / 8];
};
