#include "app_games.h"
#include "game_dino.h"
#include "game_flappy.h"
#include "game_stack.h"
#include "game_reaction.h"
#include "game_fx.h"
#include "easing.h"

using namespace GameFx;

static const char* const NAMES[] = { "DINO RUN", "FLAPPY", "STACK", "REACTION" };
static const int CARD_W = 78, CARD_H = 49, CARD_Y = 0, CARD_STEP = 86;

AppGames::AppGames() : _dm(nullptr), _storage(nullptr), _face(nullptr), _selectedGame(GameID::NONE), _menuIndex(0) {
}

void AppGames::begin(DisplayManager* dm, Storage* storage, FaceRenderer* face) {
    _dm = dm;
    _storage = storage;
    _face = face;
}

AppGames::~AppGames() {
    _exitCurrentGame();
}

void AppGames::_loadBest() {
    if (!_storage) return;
    _best[0] = _storage->getDinoHighScore();
    _best[1] = _storage->getFlappyHighScore();
    _best[2] = _storage->getStackHighScore();
    _best[3] = _storage->getReactionBest();
}

void AppGames::onEnter() {
    _selectedGame = GameID::NONE;
    _menuIndex = 0;
    _target = 0; _pos = -0.35f; _vel = 0;   // cards swing in from the right
    _launchAt = 0;
    _enterAt = millis();
    _loadBest();
}

void AppGames::onExit() {
    _exitCurrentGame();
}

bool AppGames::_playing() const {
    switch (_selectedGame) {
        case GameID::DINO: return _dino && _dino->isPlaying();
        case GameID::FLAPPY: return _flappy && _flappy->isPlaying();
        case GameID::STACK: return _stack && _stack->isPlaying();
        case GameID::REACTION: return _reaction && _reaction->isPlaying();
        default: return false;
    }
}

void AppGames::update() {
    if (_selectedGame == GameID::NONE) {
        // Springy carousel: a little overshoot, settles in ~300 ms
        _vel += (_target - _pos) * 0.22f;
        _vel *= 0.58f;
        _pos += _vel;
        if (_launchAt && millis() - _launchAt > 200) { _launchAt = 0; _startGame((GameID)_menuIndex); }
        return;
    }
    switch (_selectedGame) {
        case GameID::DINO: if (_dino) _dino->update(); break;
        case GameID::FLAPPY: if (_flappy) _flappy->update(); break;
        case GameID::STACK: if (_stack) _stack->update(); break;
        case GameID::REACTION: if (_reaction) _reaction->update(); break;
        default: break;
    }
}

void AppGames::handleTouch(TouchEvent event) {
    if (_selectedGame == GameID::NONE) {
        if (_launchAt) return;
        if (event == TouchEvent::TAP) {
            _target++;
            _menuIndex = (_menuIndex + 1) % (int)GameID::COUNT;
        } else if (event == TouchEvent::LONG_PRESS) {
            _launchAt = millis() | 1;
        }
        return;
    }
    // During play act the moment the finger lands; on Ready/Game Over act on release,
    // so a hold that ends in BACK never starts or retries a game first
    bool playing = _playing();
    if (event == TouchEvent::BACK) {
        _exitCurrentGame();
        if (_face) _face->setExpression(Expression::NEUTRAL, 300);
        return;
    }
    if (event == TouchEvent::PRESS) _pressInPlay = playing;
    else if (event == TouchEvent::TAP || event == TouchEvent::LONG_PRESS) {
        bool swallow = _pressInPlay && !playing;   // this release belongs to the press that ended the run
        _pressInPlay = false;
        if (swallow) return;
    }
    if (event == (playing ? TouchEvent::PRESS : TouchEvent::TAP)) {
        event = TouchEvent::TAP;   // games treat a tap as their one action
        switch (_selectedGame) {
            case GameID::DINO: if (_dino) _dino->handleTouch(event); break;
            case GameID::FLAPPY: if (_flappy) _flappy->handleTouch(event); break;
            case GameID::STACK: if (_stack) _stack->handleTouch(event); break;
            case GameID::REACTION: if (_reaction) _reaction->handleTouch(event); break;
            default: break;
        }
    }
}

void AppGames::_startGame(GameID id) {
    _exitCurrentGame();
    _selectedGame = id;
    _pressInPlay = false;

    switch (id) {
        case GameID::DINO:
            _dino = new GameDino(_dm, _storage, _face);
            _dino->onEnter();
            break;
        case GameID::FLAPPY:
            _flappy = new GameFlappy(_dm, _storage, _face);
            _flappy->onEnter();
            break;
        case GameID::STACK:
            _stack = new GameStack(_dm, _storage, _face);
            _stack->onEnter();
            break;
        case GameID::REACTION:
            _reaction = new GameReaction(_dm, _storage, _face);
            _reaction->onEnter();
            break;
        default: break;
    }
}

void AppGames::_exitCurrentGame() {
    bool was = _selectedGame != GameID::NONE;
    if (_dino) { delete _dino; _dino = nullptr; }
    if (_flappy) { delete _flappy; _flappy = nullptr; }
    if (_stack) { delete _stack; _stack = nullptr; }
    if (_reaction) { delete _reaction; _reaction = nullptr; }

    _selectedGame = GameID::NONE;
    if (was) { _loadBest(); _enterAt = millis(); _vel = 0.08f; }   // a nudge so the list wakes up

    if (_dm) {
        _dm->display().invertDisplay(false);
    }
}

void AppGames::render() {
    if (!_dm) return;

    if (_selectedGame == GameID::NONE) {
        _renderMenu();
    } else {
        switch (_selectedGame) {
            case GameID::DINO: if (_dino) _dino->render(); break;
            case GameID::FLAPPY: if (_flappy) _flappy->render(); break;
            case GameID::STACK: if (_stack) _stack->render(); break;
            case GameID::REACTION: if (_reaction) _reaction->render(); break;
            default: break;
        }
    }
}

// ---- Games list: a carousel of cards, each with a tiny live preview ----

// px,py = top-left of the 72x24 preview window inside a card
void AppGames::_drawPreview(int game, int px, int py, unsigned long t) {
    Adafruit_SSD1306& d = _dm->display();
    const int W = 72, H = 24;
    switch (game) {
        case 0: {   // dino hops a cactus that scrolls past
            int gy = py + H - 1;
            d.drawFastHLine(px, gy, W, SSD1306_WHITE);
            for (int k = 0; k < 6; k++) d.drawPixel(px + (k * 13 + W - (int)(t / 25) % W) % W, gy + 1 + (k & 1), SSD1306_WHITE);
            int cyc = t % 1400, cx = px + W - 6 - cyc * (W + 6) / 1400;
            int dx = px + 10, u = cx - (dx + 6);
            int hop = abs(u) < 16 ? (int)(9 * (1 - (u / 16.0f) * (u / 16.0f))) : 0;
            if (cx > px && cx < px + W - 6) GameDino::drawCactus(d, cx, gy, 0);
            GameDino::drawDino(d, dx, gy - 16 - hop, hop ? 2 : (t / 100) & 1);
            break; }
        case 1: {   // buddy-bird bobs through pipes
            int gapY = py + 7, gapH = 12;
            for (int k = 0; k < 2; k++) {
                int x = px + W - (int)((t / 30 + k * 40) % (W + 10));
                if (x < px + 1 || x > px + W - 9) continue;
                d.drawFastVLine(x + 1, py, gapY - py, SSD1306_WHITE); d.drawFastVLine(x + 6, py, gapY - py, SSD1306_WHITE);
                d.fillRoundRect(x - 1, gapY - 3, 10, 3, 1, SSD1306_WHITE);
                d.drawFastVLine(x + 1, gapY + gapH, py + H - gapY - gapH, SSD1306_WHITE); d.drawFastVLine(x + 6, gapY + gapH, py + H - gapY - gapH, SSD1306_WHITE);
                d.fillRoundRect(x - 1, gapY + gapH, 10, 3, 1, SSD1306_WHITE);
            }
            float s = sinf(t / 260.0f);
            GameFlappy::drawBird(d, px + 22, gapY + gapH / 2 + (int)roundf(s * 2), -s * 3, (t / 130) & 1, 0);
            break; }
        case 2: {   // tower grows: a block slides then drops on top
            int cyc = t % 4000, n = 1 + cyc / 1000, ph = cyc % 1000;
            int bw = 30, bx = px + (W - bw) / 2;
            for (int i = 0; i < n; i++) GameStack::drawBlock(d, bx + ((i * 5) % 7) - 3, py + H - 5 - i * 6, bw - i * 2, i);
            int y = py + H - 5 - n * 6;
            if (ph < 700) {
                int sx = px + (W - bw) / 2 + (int)roundf(sinf(ph / 700.0f * PI * 2) * 18);
                GameStack::drawBlock(d, sx, y, bw - n * 2, n);
            }
            break; }
        default: {  // reaction: wait... then FLASH
            int cyc = t % 2200, cx = px + W / 2, cy = py + H / 2;
            if (cyc < 1700) {
                drawEyes(d, cx, cy, Eyes::LOOK, sinf(t / 400.0f));
                for (int i = 0; i < 8; i++) {
                    float a = i * PI / 4 - PI / 2;
                    int x = cx + (int)roundf(cosf(a) * 16), yy = cy + (int)roundf(sinf(a) * 10);
                    if ((int)(t / 120) % 8 == i) d.fillRect(x - 1, yy - 1, 3, 3, SSD1306_WHITE); else d.drawPixel(x, yy, SSD1306_WHITE);
                }
            } else {
                d.fillRoundRect(px + 8, py + 2, W - 16, H - 4, 3, SSD1306_WHITE);
                d.setTextColor(SSD1306_BLACK); d.setCursor(cx - 12, cy - 3); d.print("TAP!"); d.setTextColor(SSD1306_WHITE);
            }
            break; }
    }
}

void AppGames::_drawCard(int game, int x, bool selected, unsigned long t) {
    Adafruit_SSD1306& d = _dm->display();
    if (x > SCREEN_W || x + CARD_W < 0) return;
    d.fillRoundRect(x, CARD_Y, CARD_W, CARD_H, 3, SSD1306_BLACK);
    d.drawRoundRect(x, CARD_Y, CARD_W, CARD_H, 3, SSD1306_WHITE);
    _drawPreview(game, x + 3, CARD_Y + 2, selected ? t : 300);   // neighbours hold still

    // Name in an inverted pill
    const char* name = NAMES[game];
    int nw = strlen(name) * 6 + 8, nx = x + (CARD_W - nw) / 2;
    d.fillRoundRect(nx, CARD_Y + 27, nw, 10, 3, SSD1306_WHITE);
    d.setTextColor(SSD1306_BLACK);
    d.setCursor(nx + 4, CARD_Y + 28); d.print(name);
    d.setTextColor(SSD1306_WHITE);

    char buf[20];
    int32_t b = _best[game];
    if (game == 3) { if (b < 9999) snprintf(buf, sizeof buf, "best %ldms", (long)b); else snprintf(buf, sizeof buf, "try me!"); }
    else if (b > 0) snprintf(buf, sizeof buf, "best %ld", (long)b);
    else snprintf(buf, sizeof buf, "try me!");
    d.setCursor(x + (CARD_W - (int)strlen(buf) * 6) / 2, CARD_Y + 39); d.print(buf);
}

void AppGames::_renderMenu() {
    Adafruit_SSD1306& d = _dm->display();
    unsigned long now = millis(), t = now - _enterAt;
    d.setTextSize(1);

    // Cards slide on the spring; index wraps so the carousel is endless
    int base = (int)floorf(_pos);
    float frac = _pos - base;
    int cx0 = (SCREEN_W - CARD_W) / 2;
    for (int k = -1; k <= 2; k++) {
        int slot = base + k;
        int game = ((slot % 4) + 4) % 4;
        int x = cx0 + (int)roundf((k - frac) * CARD_STEP);
        _drawCard(game, x, slot == _target, t);
    }

    // Launch: the chosen card bursts open to fill the screen
    if (_launchAt) {
        float p = easeOut(prog(_launchAt, 200));
        int x = (int)Easing::lerp(cx0, 0, p), w = (int)Easing::lerp(CARD_W, SCREEN_W, p);
        int h = (int)Easing::lerp(CARD_H, SCREEN_H, p);
        d.fillRoundRect(x, 0, w, h, 3, SSD1306_WHITE);
        d.fillRoundRect(x + 2, 2, w - 4, h - 4, 3, SSD1306_BLACK);
        return;
    }

    // Twinkles drift around the chosen card
    for (int i = 0; i < 3; i++) {
        float ph = fmodf(now / 1100.0f + i * 0.33f, 1.0f);
        const int P[3][2] = { {cx0 - 5, 8}, {cx0 + CARD_W + 4, 22}, {cx0 - 4, 38} };
        if (fabsf(_pos - _target) < 0.05f) sparkle(d, P[i][0], P[i][1], ph);
    }

    // Page dots: the current one is a pill that stretches as the cards move
    for (int i = 0; i < (int)GameID::COUNT; i++) {
        int x = SCREEN_W / 2 - 13 + i * 8;
        if (i == _menuIndex) d.fillRoundRect(x - 2, 51, 5 + (int)roundf(fabsf(_vel) * 12), 2, 1, SSD1306_WHITE);
        else d.drawPixel(x, 51, SSD1306_WHITE);
    }
    _dm->drawCenteredText("tap next  \xFB play", 56, 1);
}
