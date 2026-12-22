#include "ui_kit.h"
#include "easing.h"

namespace UI {

float ease(unsigned long t0, uint16_t dur) {
    if ((long)(millis() - t0) < 0) return 0;   // starts later (staggered rows)
    float t = Easing::clamp((float)(millis() - t0) / dur, 0.0f, 1.0f);
    float u = 1.0f - t;
    return 1.0f - u * u * u;   // ease-out cubic
}

int rise(unsigned long t0, int row, int dist) {
    unsigned long d = row * 45UL;
    if ((long)(millis() - t0) < (long)d) return dist;
    return (int)lroundf((1.0f - ease(t0 + d, 240)) * dist);
}

void Tween::set(float v) {
    if (v == to) return;
    from = get();
    to = v;
    t0 = millis();
}

float Tween::get() const {
    float t = Easing::clamp((float)(millis() - t0) / dur, 0.0f, 1.0f);
    if (t >= 1.0f) return to;
    float e = spring ? Easing::easeOutBack(t) : 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    return from + (to - from) * e;
}

int textW(const char* s, uint8_t size) { return strlen(s) * 6 * size; }

void textRight(Adafruit_SSD1306& d, int xRight, int y, const char* s, uint8_t size) {
    d.setTextSize(size);
    d.setCursor(xRight - textW(s, size) + size, y);   // the last column is spacing
    d.print(s);
    d.setTextSize(1);
}

void header(DisplayManager* dm, const char* title, const char* right, unsigned long enterAt, int rightW) {
    Adafruit_SSD1306& d = dm->display();
    d.setFont();
    d.setTextSize(1);
    d.fillRect(0, 0, SCREEN_W, 12, SSD1306_BLACK);
    int pw = textW(title) + 5;
    d.fillRoundRect(0, 0, pw, 10, 3, SSD1306_WHITE);
    d.setTextColor(SSD1306_BLACK);
    d.setCursor(3, 1);
    d.print(title);
    d.setTextColor(SSD1306_WHITE);
    if (right && *right) {
        rightW = dm->iconTextWidth(right);
        dm->printIconText(SCREEN_W - rightW + 1, 1, right);
        rightW += 3;
    }
    // hairline from the pill to the status, drawn out when the screen opens
    int w = (int)((SCREEN_W - rightW - pw - 3) * ease(enterAt, 320));
    if (w > 0) d.drawFastHLine(pw + 2, 4, w, SSD1306_WHITE);
}

void pageDots(Adafruit_SSD1306& d, int n, float pos, int cx) {
    if (n < 2) return;
    const int sp = 6;
    int x0 = cx - (n - 1) * sp / 2;
    d.fillRect(0, 60, SCREEN_W, 4, SSD1306_BLACK);
    for (int i = 0; i < n; i++) d.drawPixel(x0 + i * sp, 62, SSD1306_WHITE);
    int px = (int)lroundf(x0 + pos * sp);
    d.fillRoundRect(px - 3, 61, 7, 3, 1, SSD1306_WHITE);
}

void Roll::set(const char* s) {
    if (!strcmp(s, cur)) return;
    strlcpy(prev, cur, sizeof(prev));
    strlcpy(cur, s, sizeof(cur));
    t0 = millis();
}

void Roll::draw(Adafruit_SSD1306& d, int x, int y, uint8_t size, bool up, uint16_t color) const {
    static GFXcanvas1 cell(24, 24);   // one character up to size 3
    cell.cp437(true);
    const uint16_t ROLL_MS = 320;
    unsigned long el = millis() - t0;
    bool rolling = t0 && el < ROLL_MS && strlen(prev) == strlen(cur);
    float e = rolling ? ease(t0, ROLL_MS) : 1.0f;
    int h = 8 * size, cw = 6 * size;
    for (int i = 0; cur[i]; i++) {
        int cx = x + i * cw;
        if (!rolling || prev[i] == cur[i] || size > 3) {
            d.drawChar(cx, y, cur[i], color, color, size);
            continue;
        }
        int off = (int)lroundf(e * h);
        cell.fillScreen(0);
        cell.drawChar(0, up ? -off : off, prev[i], 1, 1, size);
        cell.drawChar(0, up ? h - off : off - h, cur[i], 1, 1, size);
        d.drawBitmap(cx, y, cell.getBuffer(), 24, h, color);
    }
}

void loader(Adafruit_SSD1306& d, int cx, int cy) {
    for (int i = 0; i < 3; i++) {
        float ph = (millis() % 900) / 900.0f * 2 * PI - i * 0.9f;
        float s = sinf(ph);
        int dy = s > 0 ? -(int)lroundf(s * 4) : 0;   // hop, then rest on the floor
        d.fillCircle(cx - 8 + i * 8, cy + dy, s > 0.6f ? 2 : 1, SSD1306_WHITE);
    }
}

void sparkle(Adafruit_SSD1306& d, int x, int y, int r, uint16_t c) {
    if (r <= 0) return;
    d.drawFastHLine(x - r, y, 2 * r + 1, c);
    d.drawFastVLine(x, y - r, 2 * r + 1, c);
    if (r >= 3) { d.drawPixel(x - 1, y - 1, c); d.drawPixel(x + 1, y - 1, c); d.drawPixel(x - 1, y + 1, c); d.drawPixel(x + 1, y + 1, c); }
}

void rupee(Adafruit_SSD1306& d, int x, int y, uint8_t size, uint16_t c) {
    static const uint8_t R[7] = {0x1F, 0x02, 0x1F, 0x02, 0x1C, 0x06, 0x03};   // 5 wide, bit 4 = left
    for (int r = 0; r < 7; r++)
        for (int b = 0; b < 5; b++)
            if (R[r] & (0x10 >> b)) d.fillRect(x + b * size, y + r * size, size, size, c);
}

void bar(Adafruit_SSD1306& d, int x, int y, int w, int h, float pct) {
    d.drawRoundRect(x, y, w, h, h >= 6 ? 3 : 1, SSD1306_WHITE);
    int fw = (int)lroundf(Easing::clamp(pct, 0, 100) * (w - 4) / 100.0f);
    if (fw > 0) d.fillRoundRect(x + 2, y + 2, fw, h - 4, h >= 8 ? 1 : 0, SSD1306_WHITE);
}

}  // namespace UI
