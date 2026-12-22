// ============================================================================
// DeskBuddy — Menu System Implementation
// A sprung carousel: the selected app sits in an inverted pill, neighbours peek in
// at the edges, the pet's eyes watch from above. Tap = next, check = open (zoom).
// ============================================================================
#include "menu_system.h"
#include "icons.h"
#include "easing.h"

struct MenuItem {
    AppID id;
    const char* name;
    const uint8_t* icon;
};

static const MenuItem MENU_ITEMS[MENU_ITEM_COUNT] = {
    {AppID::FACE,       "Face",     icon_face_24},
    {AppID::CLOCK,      "Clock",    icon_clock_24},
    {AppID::WEATHER,    "Weather",  icon_weather_24},
    {AppID::WORLD_INFO, "Info",     icon_info_24},
    {AppID::SERVER,     "Server",   icon_server_24},
    {AppID::GAMES,      "Games",    icon_games_24},
    {AppID::SETTINGS,   "Settings", icon_settings_24}
};

// Layout (128 x 64)
static const int CX = SCREEN_W / 2;
static const int SPACING = 44;                 // item to item; neighbours peek in at x 20 / 108
static const int ICON_CY = 31;
static const int PILL_W = 32, PILL_H = 30;
static const int EYES_Y = 3, LABEL_Y = 49, DOTS_Y = 60;
static const unsigned long ENTER_MS = 300, OPEN_MS = 240;

static GFXcanvas1 s_icon(MENU_ICON_SIZE, MENU_ICON_SIZE);   // icon + its moving parts, then scaled

static int wrap(int32_t i) { int m = i % MENU_ITEM_COUNT; return m < 0 ? m + MENU_ITEM_COUNT : m; }

void MenuSystem::begin(DisplayManager* dm) {
    _dm = dm;
    _currentIndex = 0;
    _target = 0;
    _pos = _vel = _tail = 0;
    _active = false;
    _selectedApp = AppID::NONE;
}

void MenuSystem::show(AppID from) {
    _active = true;
    _returnApp = from;
    if (_opens < 255) _opens++;
    _openAt = 0;
    _openApp = AppID::NONE;
    for (int i = 0; i < MENU_ITEM_COUNT; i++)   // reopen on the app you came from
        if (MENU_ITEMS[i].id == from) { _target = i; _currentIndex = i; }
    _pos = _tail = (float)_target;
    _vel = 0;
    _lastInteractionTime = _shownAt = _changedAt = _lastTick = millis();
    _dm->startTransition(Transition::SLIDE_UP, 250);
}

void MenuSystem::hide() {
    _active = false;
}

void MenuSystem::update() {
    if (!_active) return;
    unsigned long now = millis();
    float dt = Easing::clamp((now - _lastTick) / 1000.0f, 0.0f, 0.05f);
    _lastTick = now;

    Easing::spring(_pos, _vel, (float)_target, dt);
    _tail += (_pos - _tail) * Easing::clamp(dt * 9.0f, 0.0f, 1.0f);

    if (_openAt && _selectedApp == AppID::NONE && now - _openAt >= OPEN_MS) {
        _selectedApp = _openApp;   // zoom finished: hand over (it stays zoomed until hidden)
    }

    // Auto-hide menu if no interaction for 10 seconds
    if (!_openAt && now - _lastInteractionTime > 10000) {
        _selectedApp = _returnApp;   // nothing chosen: back where we came from
    }
}

// Draws one app icon centred on (cx, cy). live = selected and at rest: its parts move,
// t = ms since it was chosen (so the moving parts start from the still pose).
void MenuSystem::_drawIcon(int idx, int16_t cx, int16_t cy, float scale, bool live, unsigned long t) {
    GFXcanvas1& c = s_icon;
    if (!live) t = 0;
    const uint8_t* bmp = MENU_ITEMS[idx].icon;
    if (idx == 6 && (t / 700) % 2) bmp = icon_settings_b_24;   // gear ticks round
    c.fillScreen(0);
    c.drawBitmap(0, 0, bmp, MENU_ICON_SIZE, MENU_ICON_SIZE, 1);
    switch (idx) {
        case 0: {   // the pet: blinks, glances
            unsigned long b = t % 3100;
            int h = live && b < 160 ? 1 + abs((int)b - 80) * 6 / 80 : 7;
            int gx = live && (t % 6200) > 3400 && (t % 6200) < 4300 ? ((t / 6200) % 2 ? 1 : -1) : 0;
            c.fillRoundRect(6 + gx, 8 + (7 - h) / 2, 4, h, h > 3 ? 1 : 0, 1);
            c.fillRoundRect(14 + gx, 8 + (7 - h) / 2, 4, h, h > 3 ? 1 : 0, 1);
            break;
        }
        case 1: {   // hands sweep round from 10:10
            float m = PI / 3 + t * (2 * PI / 6000.0f), hr = -PI / 3 + t * (2 * PI / 72000.0f);
            c.drawLine(12, 12, 12 + (int)roundf(sinf(m) * 7), 12 - (int)roundf(cosf(m) * 7), 1);
            c.drawLine(11, 11, 11 + (int)roundf(sinf(hr) * 5), 11 - (int)roundf(cosf(hr) * 5), 1);
            break;
        }
        case 2: {   // sun rays shimmer
            static const int8_t RAYS[][2] = {{-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
            for (int i = 0; i < 4; i++) {
                int len = live ? 1 + (int)(1.5f + 1.5f * sinf(t / 260.0f + i * 1.6f)) : 2;
                int dx = RAYS[i][0], dy = RAYS[i][1];
                int r0 = dx && dy ? 5 : 7;   // diagonals start closer: same distance by eye
                c.drawLine(8 + dx * r0, 8 + dy * r0, 8 + dx * (r0 + len - 1), 8 + dy * (r0 + len - 1), 1);
            }
            break;
        }
        case 3: {   // a market line draws itself
            static const int8_t PTS[][2] = {{5, 18}, {8, 15}, {11, 16}, {14, 13}, {18, 14}};
            float reveal = live ? Easing::clamp((t % 3000) / 1400.0f, 0, 1) : 1;
            int xEnd = 5 + (int)(reveal * 13);
            for (int i = 0; i < 4; i++) {
                int x0 = PTS[i][0], y0 = PTS[i][1], x1 = PTS[i + 1][0], y1 = PTS[i + 1][1];
                if (x0 >= xEnd) break;
                if (x1 > xEnd) { y1 = y0 + (y1 - y0) * (xEnd - x0) / (x1 - x0); x1 = xEnd; }
                c.drawLine(x0, y0, x1, y1, 1);
            }
            if (live && reveal >= 1 && (t / 250) % 2) c.fillRect(17, 13, 2, 2, 1);   // the latest point pulses
            break;
        }
        case 4: {   // activity LEDs
            for (int u = 0; u < 2; u++) {
                int y = (u ? 13 : 2) + 4;
                unsigned long k = t / 140 + u * 7;
                bool a = live ? (k * 2654435761UL >> 13) & 1 : true;
                bool b = live ? (k * 40503UL >> 9) & 1 : u == 0;
                if (a) c.fillRect(5, y - 1, 2, 2, 1);
                if (b) c.fillRect(8, y - 1, 2, 2, 1);
            }
            break;
        }
        case 5: {   // buttons press in turn
            int pressed = live ? (t / 450) % 3 : 2;   // 2 = neither
            if (pressed != 0) c.fillRect(16, 8, 2, 2, 0);
            if (pressed != 1) c.fillRect(18, 11, 2, 2, 0);
            break;
        }
        default:
            break;
    }
    _dm->drawBitmapScaled(cx, cy, c.getBuffer(), MENU_ICON_SIZE, MENU_ICON_SIZE, scale);
}

void MenuSystem::render() {
    if (!_active || !_dm) return;
    using namespace Easing;
    Adafruit_SSD1306& d = _dm->display();
    unsigned long now = millis();

    float enter = clamp((now - _shownAt) / (float)ENTER_MS, 0, 1);
    float open = _openAt ? clamp((now - _openAt) / (float)OPEN_MS, 0, 1) : 0;
    float spread = (1 - easeOutCubic(enter)) + easeInCubic(open);   // neighbours pushed outward
    int32_t base = (int32_t)floorf(_pos + 0.5f);
    float off = _pos - base;                  // -0.5..0.5 from the nearest item
    bool settled = fabsf(off) < 0.02f && fabsf(_vel) < 0.3f;

    // 1. Icons, all in white; the pill then inverts whatever is under it
    for (int k = -2; k <= 2; k++) {
        float x = CX + (k - off) * SPACING;
        x += (k < 0 ? -1 : k > 0 ? 1 : 0) * spread * 48;
        if (x < -14 || x > SCREEN_W + 14) continue;
        bool sel = k == 0;
        int bob = sel && settled && !_openAt && (now % 3200) > 2900 ? -1 : 0;   // a little hop now and then
        float scale = sel ? 1 + easeInCubic(open) : 1;
        _drawIcon(wrap(base + k), (int16_t)roundf(x), ICON_CY + bob, scale, sel && settled, now - _changedAt);
    }

    // 2. The pill: shrinks while between items, pops in on entry, swells to full screen on open
    float between = fabsf(off) * 2;   // 0 at rest, 1 halfway
    float pw = PILL_W - between * 10, ph = PILL_H - between * 6;
    float pop = easeOutBack(clamp((now - _shownAt) / 280.0f, 0, 1));
    pw *= pop; ph *= pop;
    float o = easeInCubic(open);
    pw += (SCREEN_W + 8 - pw) * o;
    ph += (SCREEN_H + 8 - ph) * o;
    if (pw >= 4 && ph >= 4) {
        int w = (int)pw & ~1, h = (int)ph & ~1;   // even sizes keep it centred on the pixel grid
        d.fillRoundRect(CX - w / 2, ICON_CY - h / 2, w, h, 3 + (int)(o * 6), SSD1306_INVERSE);
    }

    // 3. Pet eyes above, watching: glance the way things move, squint shut on entry, ^ ^ on open
    int8_t look = _vel > 1.0f ? 2 : _vel < -1.0f ? -2 : 0;
    int8_t lookY = settled && !_openAt ? 1 : 0;   // resting: looking down at the choice
    if (settled && !_openAt && (now % 7000) > 4500 && (now % 7000) < 5400) {
        look = (now / 7000) % 2 ? 2 : -2;          // now and then a peek at the neighbours
        lookY = 0;
    }
    if (!_openAt || open < 0.55f) {   // the swelling pill covers them before the end
        _dm->drawMiniEyes(CX, EYES_Y, look, lookY, easeOutCubic(enter), _openAt != 0);
    }
    if (_openAt) return;   // nothing else while zooming in

    // 4. Label rises into place whenever the choice changes
    const char* name = MENU_ITEMS[_currentIndex].name;
    float lt = clamp((now - _changedAt) / 260.0f, 0, 1);
    int ly = LABEL_Y + (int)roundf((1 - easeOutBack(lt)) * 4);
    d.setTextSize(1);
    // First few menus after power-on: the label takes turns with how to use it
    if (_opens <= 3 && (now - _changedAt) > 1500 && ((now - _changedAt) / 1500) % 2) {
        _dm->drawCenteredText("tap next  \xFB open", ly, 1);
    } else {
        d.setCursor(CX - (int)strlen(name) * 3 + 1, ly);
        d.print(name);
    }

    // 5. Page indicator: a worm that stretches from the old dot to the new one
    const int DOT = 6, x0 = CX - (MENU_ITEM_COUNT - 1) * DOT / 2;
    for (int i = 0; i < MENU_ITEM_COUNT; i++) d.drawPixel(x0 + i * DOT, DOTS_Y + 1, SSD1306_WHITE);
    float head = _pos - floorf(_pos / MENU_ITEM_COUNT) * MENU_ITEM_COUNT;   // 0..count
    float tail = head - (_pos - _tail);
    if (head > MENU_ITEM_COUNT - 0.5f) head -= MENU_ITEM_COUNT, tail -= MENU_ITEM_COUNT;   // wrapping round
    if (tail < -0.5f) tail = head;            // never stretch across the whole row
    float a = fminf(head, tail), b = fmaxf(head, tail);
    int ax = x0 + (int)roundf(a * DOT) - 2, bx = x0 + (int)roundf(b * DOT) + 2;
    if (ax < x0 - 2) ax = x0 - 2;
    d.fillRoundRect(ax, DOTS_Y, bx - ax + 1, 3, 1, SSD1306_WHITE);

    // 6. A twinkle at a pill corner every few seconds
    unsigned long tw = now % 4100;
    if (enter >= 1 && tw < 450) {
        static const int8_t SPOTS[][2] = {{-20, -13}, {20, 12}, {19, -14}, {-21, 11}};
        int s = (now / 4100) % 4;
        _dm->drawSparkle(CX + SPOTS[s][0], ICON_CY + SPOTS[s][1], (uint8_t)roundf(sinf(tw / 450.0f * PI) * 2.4f));
    }
}

void MenuSystem::handleTouch(TouchEvent event) {
    if (!_active || _openAt) return;   // no input while the chosen app zooms open

    _lastInteractionTime = millis();

    switch (event) {
        case TouchEvent::TAP:
            // Next item
            _target++;
            _currentIndex = wrap(_target);
            _changedAt = millis();
            break;

        case TouchEvent::LONG_PRESS:
            // Select current: play the zoom, update() hands it over when done
            _openApp = MENU_ITEMS[_currentIndex].id;
            _openAt = millis();
            if (_openAt == 0) _openAt = 1;
            break;

        default:
            break;
    }
}
