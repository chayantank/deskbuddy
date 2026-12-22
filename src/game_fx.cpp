// ============================================================================
// DeskBuddy — shared game juice (see game_fx.h)
// ============================================================================
#include "game_fx.h"
#include "easing.h"

namespace GameFx {

// ---- Particles ----
void Particles::add(float x, float y, float vx, float vy, uint8_t life, PKind k) {
    P* q;
    if (n < N) q = &p[n++];
    else { int o = 0; for (int i = 1; i < N; i++) if (p[i].life < p[o].life) o = i; q = &p[o]; }   // recycle the oldest
    *q = { x, y, vx, vy, life, life, k };
}

void Particles::burst(float x, float y, int count, float speed, PKind k, float up) {
    for (int i = 0; i < count; i++) {
        float a = random(628) / 100.0f, v = speed * (0.4f + random(60) / 100.0f);
        add(x, y, cosf(a) * v, sinf(a) * v - up, 10 + random(12), k);
    }
}

void Particles::update(float gravity) {
    for (int i = 0; i < n;) {
        P& q = p[i];
        q.x += q.vx; q.y += q.vy; q.vy += gravity; q.vx *= 0.94f;
        if (--q.life == 0 || q.y > SCREEN_H + 4) { p[i] = p[--n]; continue; }
        i++;
    }
}

void Particles::draw(Adafruit_SSD1306& d, int dy) const {
    for (int i = 0; i < n; i++) {
        const P& q = p[i];
        int x = (int)q.x, y = (int)q.y + dy;
        bool young = q.life > q.maxLife / 2;
        if (q.kind == PKind::SPARK && young) { d.drawFastHLine(x - 1, y, 3, SSD1306_WHITE); d.drawFastVLine(x, y - 1, 3, SSD1306_WHITE); }
        else if (q.kind == PKind::PLUS) { d.drawPixel(x, y, SSD1306_WHITE); if (young) d.drawPixel(x + 1, y, SSD1306_WHITE); }
        else if (young || (q.life & 1)) d.drawPixel(x, y, SSD1306_WHITE);   // old dots flicker out
    }
}

// ---- Shake: move the whole page buffer by (dx, dy) ----
void Shake::apply(Adafruit_SSD1306& d) const {
    unsigned long t = millis() - start;
    if (!amp || t >= ms) return;
    float a = amp * (1.0f - (float)t / ms);
    int f = (int)(t / 33);
    int dx = (int)roundf(a * ((f & 1) ? 1 : -1));
    int dy = (int)roundf(a * 0.6f * ((f % 3) - 1));
    uint8_t* b = d.getBuffer();
    if (dy) for (int x = 0; x < SCREEN_W; x++) {
        uint64_t v = 0;
        for (int p = 0; p < 8; p++) v |= (uint64_t)b[x + p * SCREEN_W] << (8 * p);
        v = dy > 0 ? v << dy : v >> -dy;
        for (int p = 0; p < 8; p++) b[x + p * SCREEN_W] = (uint8_t)(v >> (8 * p));
    }
    if (dx) for (int p = 0; p < 8; p++) {
        uint8_t* row = b + p * SCREEN_W;
        if (dx > 0) { memmove(row + dx, row, SCREEN_W - dx); memset(row, 0, dx); }
        else { memmove(row, row - dx, SCREEN_W + dx); memset(row + SCREEN_W + dx, 0, -dx); }
    }
}

// ---- Pops ----
void Pops::show(int x, int y, const char* txt) {
    Pop& q = p[next]; next = (next + 1) % N;
    q.x = x; q.y = y; q.t0 = millis() | 1;
    strncpy(q.txt, txt, sizeof q.txt - 1); q.txt[sizeof q.txt - 1] = 0;
}

void Pops::draw(DisplayManager* dm) const {
    unsigned long now = millis();
    for (const Pop& q : p) {
        if (!q.t0 || now - q.t0 > 700) continue;
        unsigned long t = now - q.t0;
        if (t > 500 && (t / 50) & 1) continue;   // blink out
        int y = q.y - (int)(Easing::easeOutBack(Easing::clamp(t / 400.0f, 0, 1)) * 9);
        int w = strlen(q.txt) * 6;
        haloText(dm, q.txt, q.x - w / 2, y);
    }
}

// ---- Eyes ----
void drawEyes(Adafruit_SSD1306& d, int cx, int cy, Eyes mood, float look, int s) {
    unsigned long now = millis();
    const int w = 4 * s, h = 5 * s, sp = 9 * s;
    if (mood == Eyes::LOOK && now % 3300 < 110) mood = Eyes::SHUT;   // blink now and then
    int lx = (int)roundf(look * s * 1.5f);
    for (int side = -1; side <= 1; side += 2) {
        int ex = cx + side * sp / 2 + lx;
        switch (mood) {
            case Eyes::LOOK:
                d.fillRoundRect(ex - w / 2, cy - h / 2, w, h, s, SSD1306_WHITE);
                break;
            case Eyes::WORRIED: {
                int j = (now / 70) & 1;   // nervous quiver
                d.fillRoundRect(ex - w / 2 + j, cy - h / 2, w, h + s, s, SSD1306_WHITE);
                d.drawLine(ex - side * (w / 2 + 1), cy - h / 2 - s - 1, ex + side * (w / 2), cy - h / 2 - 3 * s, SSD1306_WHITE);
                break; }
            case Eyes::HAPPY:
                for (int k = 0; k < s; k++) {
                    d.drawLine(ex - w / 2 - s / 2, cy + s + k, ex, cy - s + k, SSD1306_WHITE);
                    d.drawLine(ex, cy - s + k, ex + w / 2 + s / 2, cy + s + k, SSD1306_WHITE);
                }
                break;
            case Eyes::DIZZY:
                d.drawLine(ex - w / 2, cy - w / 2, ex + w / 2, cy + w / 2, SSD1306_WHITE);
                d.drawLine(ex - w / 2, cy + w / 2, ex + w / 2, cy - w / 2, SSD1306_WHITE);
                if (s > 1) { d.drawLine(ex - w / 2 + 1, cy - w / 2, ex + w / 2 + 1, cy + w / 2, SSD1306_WHITE);
                             d.drawLine(ex - w / 2 + 1, cy + w / 2, ex + w / 2 + 1, cy - w / 2, SSD1306_WHITE); }
                break;
            case Eyes::STARS: {
                float ph = 0.5f + 0.5f * sinf(now / 120.0f + side);
                int r = 2 * s + (int)roundf(ph * s), q = r * 2 / 3;
                d.drawFastHLine(ex - r, cy, 2 * r + 1, SSD1306_WHITE);
                d.drawFastVLine(ex, cy - r, 2 * r + 1, SSD1306_WHITE);
                d.fillRect(ex - s / 2, cy - s / 2, s + 1, s + 1, SSD1306_WHITE);
                d.drawLine(ex - q / 2, cy - q / 2, ex + q / 2, cy + q / 2, SSD1306_WHITE);
                d.drawLine(ex - q / 2, cy + q / 2, ex + q / 2, cy - q / 2, SSD1306_WHITE);
                break; }
            case Eyes::SHUT:
                d.fillRect(ex - w / 2, cy, w, s, SSD1306_WHITE);
                break;
        }
    }
}

void art(Adafruit_SSD1306& d, int x, int y, const char* const* rows, int h, uint16_t c) {
    for (int r = 0; r < h; r++)
        for (int i = 0; rows[r][i]; i++)
            if (rows[r][i] == '#') d.drawPixel(x + i, y + r, c);
}

void sparkle(Adafruit_SSD1306& d, int x, int y, float phase, uint16_t c) {
    if (phase <= 0 || phase >= 1) return;
    int r = (int)roundf(sinf(phase * PI) * 3);
    d.drawPixel(x, y, c);
    if (r < 1) return;
    d.drawFastHLine(x - r, y, 2 * r + 1, c);
    d.drawFastVLine(x, y - r, 2 * r + 1, c);
}

void dim(Adafruit_SSD1306& d) {
    uint8_t* b = d.getBuffer();
    for (int i = 0; i < SCREEN_W * SCREEN_H / 8; i++) b[i] &= (i & 1) ? 0xAA : 0x55;
}

void haloText(DisplayManager* dm, const char* txt, int x, int y, int size) {
    Adafruit_SSD1306& d = dm->display();
    static const int8_t O[9][2] = { {-1,-1}, {0,-1}, {1,-1}, {-1,0}, {1,0}, {-1,1}, {0,1}, {1,1}, {0,0} };
    for (int i = 0; i < 9; i++) {   // black halo first, white text last
        uint16_t c = i < 8 ? SSD1306_BLACK : SSD1306_WHITE;
        int xx = x + O[i][0], yy = y + O[i][1];
        if (size == 1) dm->printIconText(xx, yy, txt, c);
        else { d.setTextSize(size); d.setTextColor(c); d.setCursor(xx, yy); d.print(txt); }
    }
    d.setTextSize(1); d.setTextColor(SSD1306_WHITE);
}

void hint(DisplayManager* dm, const char* txt, int y) {
    int w = dm->iconTextWidth(txt), x = (SCREEN_W - w) / 2;
    dm->display().fillRoundRect(x - 3, y - 2, w + 6, 11, 3, SSD1306_BLACK);
    dm->printIconText(x, y, txt);
}

float prog(unsigned long t0, uint16_t ms) {
    return Easing::clamp((float)(millis() - t0) / ms, 0.0f, 1.0f);
}

void drawReady(DisplayManager* dm, const char* title, const char* bestTxt, unsigned long t0, int titleY, int hintY) {
    Adafruit_SSD1306& d = dm->display();
    // Title drops in with a little overshoot
    int y = (int)Easing::lerp(-18, titleY, Easing::easeOutBack(prog(t0, 380)));
    int tw = strlen(title) * 12, tx = (SCREEN_W - tw) / 2;
    haloText(dm, title, tx, y, 2);
    if (bestTxt && millis() - t0 > 250) {
        int bw = strlen(bestTxt) * 6;
        haloText(dm, bestTxt, (SCREEN_W - bw) / 2, y + 18);
    }
    // Hint slides up, then breathes so it reads as "touch me"
    const char* h = "tap start  \x1B exit";
    int hy = (int)Easing::lerp(SCREEN_H + 2, hintY, easeOut(prog(t0 + 150, 300)));
    hint(dm, h, hy);
    float br = 0.5f + 0.5f * sinf(millis() / 260.0f);
    int pad = 3 + (int)roundf(br * 2), w = dm->iconTextWidth(h);
    d.drawRoundRect((SCREEN_W - w) / 2 - pad, hy - pad + 1, w + 2 * pad, 7 + 2 * pad - 2, 3, SSD1306_WHITE);
}

void drawGameOver(DisplayManager* dm, const char* title, int score, const char* bestTxt,
                  bool newBest, unsigned long t0, const char* unit) {
    Adafruit_SSD1306& d = dm->display();
    unsigned long now = millis();
    dim(d);
    const int pw = 108, ph = 46, px = (SCREEN_W - pw) / 2;
    int py = (int)Easing::lerp(-ph - 2, 2, Easing::easeOutBack(prog(t0, 320)));
    d.fillRoundRect(px, py, pw, ph, 3, SSD1306_BLACK);
    d.drawRoundRect(px, py, pw, ph, 3, SSD1306_WHITE);
    d.setTextSize(1);
    int tw = strlen(title) * 6;
    d.setCursor(px + (pw - tw) / 2, py + 4); d.print(title);

    // Buddy's reaction on the left, score counting up on the right
    drawEyes(d, px + 17, py + 21, newBest ? Eyes::STARS : (now - t0 < 1400 ? Eyes::DIZZY : Eyes::LOOK), 0, 2);
    float c = easeOut(prog(t0 + 200, 650));
    int shown = (int)roundf(score * c);
    char buf[12];
    snprintf(buf, sizeof buf, "%d%s", shown, unit ? unit : "");
    int sz = strlen(buf) > 5 ? 1 : 2;
    int sw = strlen(buf) * 6 * sz, sx = px + 34 + (pw - 34 - sw) / 2;
    int bump = (c < 1) ? 0 : (int)roundf(2 * sinf(Easing::clamp((now - t0 - 850) / 200.0f, 0, 1) * PI));
    d.setTextSize(sz);
    d.setCursor(sx, py + 15 - bump + (sz == 1 ? 4 : 0)); d.print(buf);
    d.setTextSize(1);

    if (newBest && c >= 1) {
        // NEW BEST pill pops in, sparkles twinkle around the panel
        float pp = Easing::easeOutBack(prog(t0 + 850, 260));
        int bw = 62, bx = px + 34 + (pw - 34 - bw) / 2, by = py + 33 + (int)((1 - pp) * 6);
        d.fillRoundRect(bx, by, bw, 10, 3, SSD1306_WHITE);
        d.setTextColor(SSD1306_BLACK);
        d.setCursor(bx + 4, by + 1); d.print("NEW BEST!");
        d.setTextColor(SSD1306_WHITE);
        static const int8_t S[6][2] = { {4, 8}, {122, 12}, {8, 40}, {118, 44}, {64, 1}, {30, 50} };
        for (int i = 0; i < 6; i++) sparkle(d, S[i][0], S[i][1] + (py - 2), fmodf(now / 900.0f + i * 0.37f, 1.0f));
    } else if (bestTxt && c >= 1) {
        int bw = strlen(bestTxt) * 6;
        d.setCursor(px + 34 + (pw - 34 - bw) / 2, py + 34); d.print(bestTxt);
    }
    if (overReady(t0)) hint(dm, "tap retry  \x1B exit", 54);
}

} // namespace GameFx
