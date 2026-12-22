// ============================================================================
// DeskBuddy — Display Manager Implementation
// ============================================================================
#include "display_manager.h"
#include "easing.h"
#include <Wire.h>

bool DisplayManager::begin() {
    Wire.begin(PIN_SDA, PIN_SCL);
    Wire.setClock(400000); // 400kHz I2C fast mode
    
    if (!_display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
        return false;
    }
    
    _display.clearDisplay();
    _display.setTextColor(SSD1306_WHITE);
    _display.cp437(true);   // real code page 437: hints use its check (0xFB) and arrow (0x1B) glyphs
    _display.setTextSize(1);
    _display.setTextWrap(false);
    _display.display();
    
    _lastFrameTime = millis();
    _fpsTimer = millis();
    return true;
}

void DisplayManager::clear() {
    _display.clearDisplay();
}

void DisplayManager::show() {
    if (_transActive) {
        _renderTransition();
    }
    memcpy(_lastFrame, _display.getBuffer(), sizeof(_lastFrame));
    _display.display();
}

void DisplayManager::setBrightness(uint8_t level) {
    // SSD1306 brightness via contrast command
    const uint8_t levels[] = {0x01, 0x40, 0xA0, 0xFF};
    uint8_t idx = level > 3 ? 3 : level;
    _display.ssd1306_command(SSD1306_SETCONTRAST);
    _display.ssd1306_command(levels[idx]);
}

void DisplayManager::setFlip(bool flipped) {
    if (flipped) {
        _display.ssd1306_command(SSD1306_SEGREMAP);       // flip horizontal
        _display.ssd1306_command(SSD1306_COMSCANINC);      // flip vertical
    } else {
        _display.ssd1306_command(SSD1306_SEGREMAP | 0x1);
        _display.ssd1306_command(SSD1306_COMSCANDEC);
    }
}

void DisplayManager::beginFrame() {
    clear();
}

bool DisplayManager::endFrame() {
    unsigned long now = millis();
    unsigned long elapsed = now - _lastFrameTime;
    
    if (elapsed < FRAME_TIME_MS) {
        return false; // too early
    }
    
    show();
    _lastFrameTime = now;
    _frameCount++;
    
    // Measure FPS every second
    if (now - _fpsTimer >= 1000) {
        _measuredFPS = _frameCount;
        _frameCount = 0;
        _fpsTimer = now;
    }
    
    return true;
}

void DisplayManager::captureScreen() {
    memcpy(_transFromBuf, _lastFrame, sizeof(_transFromBuf));
}

void DisplayManager::startTransition(Transition type, uint16_t durationMs) {
    captureScreen();
    _transType = type;
    _transDuration = durationMs;
    _transStart = millis();
    _transActive = true;
}

// A screen column (64 rows) as one word: bit y = row y
static uint64_t column(const uint8_t* buf, int x) {
    uint64_t c = 0;
    for (int p = 0; p < SCREEN_H / 8; p++) c |= (uint64_t)buf[p * SCREEN_W + x] << (p * 8);
    return c;
}

static void putColumn(uint8_t* buf, int x, uint64_t c) {
    for (int p = 0; p < SCREEN_H / 8; p++) buf[p * SCREEN_W + x] = (uint8_t)(c >> (p * 8));
}

static uint64_t rowMask(int y0, int y1) {   // rows [y0, y1)
    y0 = y0 < 0 ? 0 : y0; y1 = y1 > SCREEN_H ? SCREEN_H : y1;
    if (y1 <= y0) return 0;
    uint64_t hi = y1 >= 64 ? ~0ULL : ((1ULL << y1) - 1);
    return hi & ~((1ULL << y0) - 1);
}

void DisplayManager::_renderTransition() {
    unsigned long elapsed = millis() - _transStart;
    float t = Easing::clamp((float)elapsed / _transDuration, 0.0f, 1.0f);
    if (t >= 1.0f) {
        _transActive = false;
        return;
    }

    uint8_t* cur = _display.getBuffer();
    static uint8_t next[SCREEN_W * SCREEN_H / 8];   // the new screen, as drawn this frame
    memcpy(next, cur, sizeof(next));

    switch (_transType) {
        case Transition::SLIDE_LEFT:
        case Transition::SLIDE_RIGHT: {
            // new screen pushes the old one out sideways
            int off = (int)(Easing::easeOutCubic(t) * SCREEN_W);
            bool left = _transType == Transition::SLIDE_LEFT;
            for (int x = 0; x < SCREEN_W; x++) {
                int src = left ? x + off : x - off;
                uint64_t c = src >= 0 && src < SCREEN_W ? column(_transFromBuf, src)
                                                        : column(next, left ? src - SCREEN_W : src + SCREEN_W);
                putColumn(cur, x, c);
            }
            break;
        }

        case Transition::SLIDE_UP: {
            // pixel-exact: the new screen rises from below, pushing the old one up
            int off = (int)(Easing::easeOutCubic(t) * SCREEN_H);
            for (int x = 0; x < SCREEN_W; x++) {
                uint64_t o = column(_transFromBuf, x), n = column(next, x);
                uint64_t c = off <= 0 ? o : off >= 64 ? n : (o >> off) | (n << (64 - off));
                putColumn(cur, x, c);
            }
            break;
        }

        case Transition::IRIS:
        case Transition::FADE: {
            // new screen inside a growing circle, old outside, a 1 px rim on the edge
            float r = Easing::easeInOutCubic(t) * 73.0f;
            float r2 = r * r;
            for (int x = 0; x < SCREEN_W; x++) {
                float dx = x + 0.5f - SCREEN_W / 2;
                uint64_t m = 0;
                if (dx * dx < r2) {
                    int h = (int)sqrtf(r2 - dx * dx);
                    m = rowMask(SCREEN_H / 2 - h, SCREEN_H / 2 + h);
                }
                putColumn(cur, x, (column(next, x) & m) | (column(_transFromBuf, x) & ~m));
            }
            if (r > 2) _display.drawCircle(SCREEN_W / 2, SCREEN_H / 2, (int16_t)r, SSD1306_WHITE);
            break;
        }

        default:
            break;
    }
}

void DisplayManager::drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t pct) {
    _display.drawRoundRect(x, y, w, h, 2, SSD1306_WHITE);
    int16_t fillW = ((w - 4) * pct) / 100;
    if (fillW > 0) {
        _display.fillRoundRect(x + 2, y + 2, fillW, h - 4, 1, SSD1306_WHITE);
    }
}

static bool isIcon(char c) { return c == '\xFB' || c == '\x1B'; }

int DisplayManager::iconTextWidth(const char* text) {
    int w = 0;
    for (const char* p = text; *p; p++) w += isIcon(*p) ? 8 : 6;
    return w;
}

void DisplayManager::printIconText(int16_t x, int16_t y, const char* text, uint16_t color) {
    uint16_t bg = color == SSD1306_WHITE ? SSD1306_BLACK : SSD1306_WHITE;
    _display.setTextSize(1);
    for (const char* p = text; *p; p++) {
        if (!isIcon(*p)) {
            _display.drawChar(x, y, *p, color, color, 1);   // bg == fg: transparent
            x += 6;
            continue;
        }
        int cx = x + 3, cy = y + 3;
        _display.fillCircle(cx, cy, 3, color);
        if (*p == '\xFB') {   // check
            _display.drawLine(cx - 2, cy, cx - 1, cy + 1, bg);
            _display.drawLine(cx - 1, cy + 1, cx + 2, cy - 2, bg);
        } else {               // back arrow
            _display.drawLine(cx - 2, cy, cx + 2, cy, bg);
            _display.drawPixel(cx - 1, cy - 1, bg);
            _display.drawPixel(cx - 1, cy + 1, bg);
        }
        x += 8;
    }
}

void DisplayManager::drawCenteredText(const char* text, int16_t y, uint8_t textSize) {
    if (textSize == 1 && (strchr(text, '\xFB') || strchr(text, '\x1B'))) {
        printIconText((SCREEN_W - iconTextWidth(text)) / 2, y, text);
        return;
    }
    _display.setTextSize(textSize);
    int16_t x1, y1;
    uint16_t w, h;
    _display.getTextBounds(text, 0, y, &x1, &y1, &w, &h);
    _display.setCursor((SCREEN_W - w) / 2, y);
    _display.print(text);
}

void DisplayManager::drawScrollingText(const char* text, int16_t y, int16_t &scrollX, uint8_t textSize) {
    _display.setTextSize(textSize);
    int16_t x1, y1;
    uint16_t tw, th;
    _display.getTextBounds(text, 0, 0, &x1, &y1, &tw, &th);
    
    if ((int16_t)tw <= SCREEN_W) {
        // Fits on screen, just center it
        drawCenteredText(text, y, textSize);
        scrollX = 0;
        return;
    }
    
    // Scroll with padding
    _display.setCursor(-scrollX, y);
    _display.print(text);
    scrollX += MENU_SCROLL_SPEED;
    if (scrollX > (int16_t)(tw + 40)) {
        scrollX = -SCREEN_W;
    }
}

void DisplayManager::drawRoundedBox(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, bool filled) {
    if (filled) {
        _display.fillRoundRect(x, y, w, h, r, SSD1306_WHITE);
    } else {
        _display.drawRoundRect(x, y, w, h, r, SSD1306_WHITE);
    }
}

void DisplayManager::drawDottedLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    int16_t dx = abs(x1 - x0), dy = abs(y1 - y0);
    int16_t sx = x0 < x1 ? 1 : -1;
    int16_t sy = y0 < y1 ? 1 : -1;
    int16_t err = dx - dy;
    int count = 0;
    
    while (true) {
        if (count % 3 == 0) {
            _display.drawPixel(x0, y0, SSD1306_WHITE);
        }
        count++;
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

void DisplayManager::drawWifiStrength(int16_t x, int16_t y, int8_t rssi) {
    int bars = 0;
    if (rssi > -50) bars = 4;
    else if (rssi > -60) bars = 3;
    else if (rssi > -70) bars = 2;
    else if (rssi > -80) bars = 1;
    
    for (int i = 0; i < 4; i++) {
        int bh = 2 + i * 2;
        int bx = x + i * 4;
        int by = y + 8 - bh;
        if (i < bars) {
            _display.fillRect(bx, by, 3, bh, SSD1306_WHITE);
        } else {
            _display.drawRect(bx, by, 3, bh, SSD1306_WHITE);
        }
    }
}

void DisplayManager::drawBitmapScaled(int16_t cx, int16_t cy, const uint8_t* bmp, int16_t w, int16_t h,
                                      float scale, uint16_t color) {
    int16_t dw = (int16_t)(w * scale + 0.5f), dh = (int16_t)(h * scale + 0.5f);
    if (dw <= 0 || dh <= 0) return;
    int16_t x0 = cx - dw / 2, y0 = cy - dh / 2;
    if (dw == w && dh == h) { _display.drawBitmap(x0, y0, bmp, w, h, color); return; }
    int16_t bw = (w + 7) / 8;
    for (int16_t y = 0; y < dh; y++) {
        int16_t sy = y * h / dh;
        for (int16_t x = 0; x < dw; x++) {
            int16_t sx = x * w / dw;
            if (pgm_read_byte(&bmp[sy * bw + sx / 8]) & (0x80 >> (sx & 7))) _display.drawPixel(x0 + x, y0 + y, color);
        }
    }
}

void DisplayManager::drawSparkle(int16_t x, int16_t y, uint8_t size, uint16_t color) {
    _display.drawPixel(x, y, color);
    if (size == 0) return;
    _display.drawFastHLine(x - size, y, size * 2 + 1, color);
    _display.drawFastVLine(x, y - size, size * 2 + 1, color);
    if (size >= 3) {   // big twinkle: thin tips, a fuller centre
        _display.drawFastHLine(x - 1, y - 1, 3, color);
        _display.drawFastHLine(x - 1, y + 1, 3, color);
    }
}

void DisplayManager::drawMiniEyes(int16_t cx, int16_t y, int8_t lookX, int8_t lookY, float open, bool happy) {
    const int W = 5, H = 8, GAP = 6;
    unsigned long now = millis();
    // blink every 3.7 s (a double blink every third time), glance aside now and then
    unsigned long ph = now % 3700;
    bool doubleBlink = (now / 3700) % 3 == 0;
    float blink = 1.0f;
    if (ph < 140) blink = fabsf(ph - 70) / 70.0f;
    else if (doubleBlink && ph >= 260 && ph < 400) blink = fabsf(ph - 330) / 70.0f;
    if (lookX == 0 && lookY == 0) {
        unsigned long g = now % 5300;
        int which = (now / 5300) % 3;
        if (g > 2000 && g < 2900) lookX = which == 0 ? -2 : which == 1 ? 2 : 0, lookY = which == 2 ? 1 : 0;
    }
    int h = (int)(H * Easing::clamp(open, 0.0f, 1.0f) * blink + 0.5f);
    if (h < 1) h = 1;
    for (int e = 0; e < 2; e++) {
        int x = cx - GAP / 2 - W + e * (W + GAP) + lookX;
        int ey = y + lookY + (H - h) / 2;
        _display.fillRoundRect(x, ey, W, h, h >= 5 ? 2 : 0, SSD1306_WHITE);
        if (happy && h > 3) _display.fillRoundRect(x - 2, ey + h / 2, W + 4, h, 4, SSD1306_BLACK);   // cheek: ^ ^
    }
}

void DisplayManager::drawBootLogo(unsigned long ms) {
    using namespace Easing;
    Adafruit_SSD1306& d = _display;
    const int EY = 17, EW = 16, EH = 24, EGAP = 14;   // eye centre row, eye size, gap
    // 1. a power-on line stretches out (0-150 ms), 2. it opens into two eyes (120-520 ms)
    if (ms < 150) {
        int w = (int)(easeOutCubic(ms / 150.0f) * (EW * 2 + EGAP));
        d.drawFastHLine(SCREEN_W / 2 - w / 2, EY, w, SSD1306_WHITE);
        return;
    }
    float open = clamp((ms - 120.0f) / 400.0f, 0, 1);
    float h = EH * easeOutBack(open);
    if (ms > 760 && ms < 900) h *= fabsf(ms - 830.0f) / 70.0f;   // first blink
    int look = ms > 1150 && ms < 1450 ? 3 : 0;                    // glance at the name, then back
    float happy = clamp((ms - 1450.0f) / 150.0f, 0, 1);   // a circle rises under each eye: ^ ^
    int ih = h < 2 ? 2 : (int)h;
    for (int e = 0; e < 2; e++) {
        int x = SCREEN_W / 2 - EGAP / 2 - EW + e * (EW + EGAP) + look;
        int y = EY - ih / 2;
        d.fillRoundRect(x, y, EW, ih, ih > 10 ? 5 : ih / 2, SSD1306_WHITE);
        if (happy > 0) {   // the face engine's cheek: a round black shape pushing up from below
            int top = y + ih - (int)(easeOutCubic(happy) * ih * 0.55f);
            d.fillRoundRect(x - 3, top, EW + 6, ih, (EW + 6) / 2, SSD1306_BLACK);
        }
    }
    // 3. the name drops in letter by letter (500-1100 ms)
    static const char NAME[] = "DeskBuddy";
    const int n = sizeof(NAME) - 1, TX = (SCREEN_W - (n * 12 - 2)) / 2, TY = 38;
    d.setTextSize(2);
    for (int i = 0; i < n; i++) {
        float lt = clamp((ms - 500.0f - i * 55) / 220.0f, 0, 1);
        if (lt <= 0) break;
        int y = TY - (int)((1.0f - easeOutBack(lt)) * 8);
        d.drawChar(TX + i * 12, y, NAME[i], SSD1306_WHITE, SSD1306_WHITE, 2);
    }
    d.setTextSize(1);
    // 4. an underline grows from the middle, with a twinkle at its end
    float u = clamp((ms - 1050.0f) / 250.0f, 0, 1);
    if (u > 0) {
        int w = (int)(easeOutCubic(u) * (n * 12 - 2));
        d.drawFastHLine(SCREEN_W / 2 - w / 2, TY + 18, w, SSD1306_WHITE);
    }
    float sp = clamp((ms - 1300.0f) / 400.0f, 0, 1);
    if (sp > 0 && sp < 1) drawSparkle(TX + n * 12 + 1, TY - 3, (uint8_t)(sinf(sp * PI) * 3.4f));
}

void DisplayManager::drawHoldIcon(HoldIcon icon, float p) {
    Adafruit_SSD1306& d = _display;
    const int cx = 119, cy = 8;
    unsigned long now = millis();
    if (icon != _holdIcon || now - _holdSeen > 100) _holdChanged = now;   // new phase, or a new touch
    _holdIcon = icon;
    _holdSeen = now;
    float pt = Easing::clamp((now - _holdChanged) / 200.0f, 0, 1);
    int r = 6 + (icon == HoldIcon::RING ? 0 : (int)roundf(2.4f * sinf(pt * PI)));   // swells 6 -> 8 -> 6
    d.fillCircle(cx, cy, 9, SSD1306_BLACK);
    if (icon == HoldIcon::RING) {
        // dotted track, a 2 px arc filling clockwise from 12 o'clock, a round head on the arc
        for (int i = 0; i < 24; i += 2) {
            float a = i * (2 * PI / 24);
            d.drawPixel(cx + (int)roundf(sinf(a) * 6), cy - (int)roundf(cosf(a) * 6), SSD1306_WHITE);
        }
        float end = Easing::clamp(p, 0, 1) * 2 * PI;
        for (float a = 0; a <= end; a += 0.06f) {
            float s = sinf(a), c = cosf(a);
            d.drawPixel(cx + (int)roundf(s * 6), cy - (int)roundf(c * 6), SSD1306_WHITE);
            d.drawPixel(cx + (int)roundf(s * 5), cy - (int)roundf(c * 5), SSD1306_WHITE);
        }
        if (p > 0.02f) d.fillCircle(cx + (int)roundf(sinf(end) * 5.5f), cy - (int)roundf(cosf(end) * 5.5f), 1, SSD1306_WHITE);
        return;
    }
    if (icon == HoldIcon::CANCEL) {   // hollow: letting go does nothing
        d.drawCircle(cx, cy, r, SSD1306_WHITE);
        d.drawLine(cx - 3, cy - 3, cx + 3, cy + 3, SSD1306_WHITE);
        d.drawLine(cx - 3, cy + 3, cx + 3, cy - 3, SSD1306_WHITE);
        return;
    }
    d.fillCircle(cx, cy, r, SSD1306_WHITE);
    if (icon == HoldIcon::CHECK) {
        d.drawLine(cx - 3, cy, cx - 1, cy + 2, SSD1306_BLACK);
        d.drawLine(cx - 1, cy + 2, cx + 3, cy - 2, SSD1306_BLACK);
        d.drawLine(cx - 3, cy + 1, cx - 1, cy + 3, SSD1306_BLACK);   // 2 px stroke
        d.drawLine(cx - 1, cy + 3, cx + 3, cy - 1, SSD1306_BLACK);
    } else if (icon == HoldIcon::BACK) {
        d.drawLine(cx - 3, cy, cx + 3, cy, SSD1306_BLACK);
        d.drawLine(cx - 3, cy, cx, cy - 3, SSD1306_BLACK);
        d.drawLine(cx - 3, cy, cx, cy + 3, SSD1306_BLACK);
        d.drawLine(cx - 2, cy, cx + 1, cy - 3, SSD1306_BLACK);   // 2 px stroke
        d.drawLine(cx - 2, cy, cx + 1, cy + 3, SSD1306_BLACK);
    } else {   // heart, beating while held
        int beat = (now - _holdChanged) % 900 < 120 ? 1 : 0;
        if (beat) d.fillCircle(cx, cy, r + 1, SSD1306_WHITE);
        d.fillCircle(cx - 2, cy - 1, 2, SSD1306_BLACK);
        d.fillCircle(cx + 2, cy - 1, 2, SSD1306_BLACK);
        d.fillTriangle(cx - 4, cy, cx + 4, cy, cx, cy + 4, SSD1306_BLACK);
    }
}
