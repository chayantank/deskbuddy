// ============================================================================
// DeskBuddy — Dino Runner Game Implementation
// ============================================================================
#include "game_dino.h"
#include "easing.h"

using namespace GameFx;

#define GROUND_Y 54
#define DINO_X 16
static const float GRAVITY = 0.55f, JUMP_V = -5.3f;   // ~25 px high, ~19 frames in the air

// ---- Art ----
static const char* const DINO[] = {
    ".........######.",
    "........##.#####",
    "........########",
    "........########",
    "........#####...",
    "........#######.",
    "#......#####....",
    "#.....######....",
    "##...#########..",
    "###.#######..#..",
    "##########......",
    ".#########......",
    "..#######.......",
};
static const char* const LEGS[3][3] = {
    { "...##..##.......", "...#....##......", "...##..........." },   // run A
    { "...##..##.......", "....##..#.......", "........##......" },   // run B
    { "...##..##.......", "...#....#.......", "...##...##......" },   // standing / jump
};
static const char* const CACTUS[] = {
    "..##..", "..##..", "..##.#", "#.##.#", "#.##.#", "#.####",
    "####..", "..##..", "..##..", "..##..", "..##..", "..##..",
};
static const char* const CACTUS_S[] = {
    ".#...", ".#..#", "##..#", ".####", ".#...", ".#...", ".#...", ".#...", ".#...",
};
static const char* const BIRD[2][6] = {
    { "....##......", "....###.....", ".##.####....", "############", ".#########..", "............" },
    { "............", ".##.........", "############", ".#########..", "....###.....", "....##......" },
};

void GameDino::drawDino(Adafruit_SSD1306& d, int x, int y, int frame) {
    art(d, x, y, DINO, 13);
    art(d, x, y + 13, LEGS[frame >= 2 ? 2 : frame], 3);
    if (frame == 3) {   // dead: X for an eye
        d.drawPixel(x + 10, y + 1, SSD1306_WHITE);
        d.drawPixel(x + 9, y, SSD1306_BLACK); d.drawPixel(x + 11, y, SSD1306_BLACK);
        d.drawPixel(x + 9, y + 2, SSD1306_BLACK); d.drawPixel(x + 11, y + 2, SSD1306_BLACK);
        d.drawPixel(x + 10, y + 1, SSD1306_BLACK);
    }
}

void GameDino::drawCactus(Adafruit_SSD1306& d, int x, int groundY, int kind) {
    art(d, x, groundY - 12, CACTUS, 12);
    if (kind == 1) art(d, x + 6, groundY - 9, CACTUS_S, 9);
}

// Obstacle rectangles (x, top, w, h) in screen space
static void obsBox(int type, float ox, int& x, int& y, int& w, int& h) {
    x = (int)ox;
    switch (type) {
        case 0: y = GROUND_Y - 12; w = 6; h = 12; break;
        case 1: y = GROUND_Y - 12; w = 11; h = 12; break;
        case 2: y = GROUND_Y - 10; w = 12; h = 6; break;    // low bird: jump it
        default: y = GROUND_Y - 22; w = 12; h = 6; break;   // high bird: stay down
    }
}

GameDino::GameDino(DisplayManager* dm, Storage* storage, FaceRenderer* face)
    : _dm(dm), _storage(storage), _face(face) {
}

void GameDino::onEnter() {
    _state = 0;
    _t0 = millis();
    _hiScore = _storage ? _storage->getDinoHighScore() : 0;
    _dinoY = GROUND_Y;
    if (_face) _face->setExpression(Expression::PLAYFUL, 200);
}

void GameDino::_start() {
    _state = 1;
    _t0 = millis();
    _score = 0; _dist = 0; _frame = 0; _speed = 0;
    _newBest = false;
    for (int i = 0; i < MAX_OBSTACLES; i++) _obs[i].active = false;
    _nextGap = 110;
    _fx.clear(); _pops.clear();
    _isJumping = true; _dinoVY = JUMP_V * 0.6f;   // little hop as the run begins
    _dinoY = GROUND_Y;
}

void GameDino::update() {
    unsigned long now = millis();
    _fx.update(0.12f);
    for (float& c : _cloudX) { c -= _state == 1 ? _speed * 0.15f : 0.1f; if (c < -20) c = SCREEN_W + random(40); }
    if (_state != 1) return;
    _frame++;

    // Speed eases in over the first half second, then climbs with the score
    float target = min(3.0f + _score * 0.0025f, 6.5f);
    _speed = target * easeOut(prog(_t0, 500));
    _dist += _speed;
    int score = (int)(_dist / 6);
    if (score / 100 > _score / 100) {
        char b[8]; snprintf(b, sizeof b, "%d", score / 100 * 100);
        _pops.show(64, 18, b);
        _fx.burst(64, 6, 8, 1.6f, PKind::SPARK);
        _happyUntil = now + 900;
    }
    _score = score;

    // Physics
    if (_isJumping) {
        _dinoVY += GRAVITY;
        _dinoY += _dinoVY;
        if (_dinoY >= GROUND_Y) {
            _dinoY = GROUND_Y; _isJumping = false; _dinoVY = 0;
            for (int i = 0; i < 4; i++) _fx.add(DINO_X + 5, GROUND_Y - 1, -0.6f - random(10) / 10.0f, -0.4f - random(6) / 10.0f, 8 + random(6));
            _fx.add(DINO_X + 7, GROUND_Y - 1, 0.6f, -0.5f, 8);
        }
    } else if (_frame % 5 == 0) {
        _fx.add(DINO_X + 4, GROUND_Y - 1, -_speed * 0.25f, -0.3f, 7);   // dust kicked up while running
    }

    // Obstacles
    for (int i = 0; i < MAX_OBSTACLES; i++) {
        Obstacle& o = _obs[i];
        if (!o.active) continue;
        o.x -= _speed * (o.type >= 2 ? 1.12f : 1.0f);   // birds fly a touch faster
        if (!o.passed && o.x + 12 < DINO_X + 4) { o.passed = true; if (_happyUntil < now + 300) _happyUntil = now + 300; }
        if (o.x < -16) o.active = false;
    }
    _nextGap -= _speed;
    if (_nextGap <= 0) {
        for (int i = 0; i < MAX_OBSTACLES; i++) if (!_obs[i].active) { _spawnObstacle(i); break; }
        // Leave room to land and jump again at the current speed, plus some breathing space
        float air = _speed * 2 * -JUMP_V / GRAVITY;
        _nextGap = air + 24 + random((int)(40 + _speed * 10));
    }

    for (int i = 0; i < MAX_OBSTACLES; i++) if (_obs[i].active && _hit(_obs[i])) { _gameOver(); break; }
}

void GameDino::_spawnObstacle(int index) {
    Obstacle& o = _obs[index];
    o.active = true; o.passed = false;
    o.x = SCREEN_W + 2;
    int r = random(100);
    if (_score > 250 && r < 18) o.type = 3;
    else if (_score > 150 && r < 36) o.type = 2;
    else if (_score > 80 && r < 60) o.type = 1;
    else o.type = 0;
}

bool GameDino::_hit(const Obstacle& o) const {
    int dx = DINO_X + 4, dw = 8, dtop = (int)_dinoY - 14, dh = 13;
    int x, y, w, h; obsBox(o.type, o.x, x, y, w, h);
    return dx < x + w - 1 && dx + dw > x + 1 && dtop < y + h - 1 && dtop + dh > y + 1;
}

void GameDino::_gameOver() {
    _state = 2;
    _t0 = millis();
    _shake.kick(3, 280);
    _fx.burst(DINO_X + 12, _dinoY - 8, 10, 2.2f, PKind::SPARK, 0.5f);
    if (_score > _hiScore) {
        _hiScore = _score;
        _newBest = true;
        if (_storage) _storage->setDinoHighScore(_hiScore);
    }
    if (_face) _face->onGameOver(); // dizzy
}

void GameDino::handleTouch(TouchEvent event) {
    if (event != TouchEvent::TAP) return;
    if (_state == 0) _start();
    else if (_state == 1) {
        if (!_isJumping) {
            _isJumping = true;
            _dinoVY = JUMP_V;
            _fx.add(DINO_X + 4, GROUND_Y - 1, -1.0f, -0.6f, 8);
            _fx.add(DINO_X + 8, GROUND_Y - 1, 0.4f, -0.6f, 8);
        }
    } else if (_state == 2 && millis() - _t0 > 350 + 550) {
        _start();   // straight back into a run
    }
}

void GameDino::render() {
    Adafruit_SSD1306& d = _dm->display();
    unsigned long now = millis();

    // Clouds drift slowly (parallax), ground pebbles race past
    for (int i = 0; i < 2 && _state != 0; i++) {   // (no clouds behind the Ready title)
        int cx = (int)_cloudX[i], cy = 12 + i * 9;
        d.drawRoundRect(cx, cy, 14, 5, 2, SSD1306_WHITE);
        d.drawRoundRect(cx + 4, cy - 3, 7, 5, 2, SSD1306_WHITE);
        d.fillRect(cx + 5, cy, 5, 2, SSD1306_BLACK);
    }
    d.drawFastHLine(0, GROUND_Y, SCREEN_W, SSD1306_WHITE);
    int off = (int)_dist;
    for (int k = 0; k < 12; k++) {
        int x = ((k * 53 + k * k * 11) % 160 - off % 160 + 160) % 160 - 16;
        int y = GROUND_Y + 2 + (k % 3) * 3;
        d.drawFastHLine(x, y, 1 + (k % 4 == 0 ? 2 : 0), SSD1306_WHITE);
    }

    for (int i = 0; i < MAX_OBSTACLES; i++) {
        const Obstacle& o = _obs[i];
        if (!o.active) continue;
        if (o.type < 2) drawCactus(d, (int)o.x, GROUND_Y, o.type);
        else {
            int x, y, w, h; obsBox(o.type, o.x, x, y, w, h);
            art(d, x, y, BIRD[(now / 160) & 1], 6);
        }
    }

    // Dino: run cycle on the ground, breathing bob while waiting
    int dy = (int)_dinoY - 16;
    int frame = _state == 2 ? 3 : _isJumping ? 2 : _state == 1 ? (_frame / 3) & 1 : 2;
    if (_state == 0 && (now / 600) & 1) dy += 1;
    drawDino(d, DINO_X, dy, frame);
    _fx.draw(d);

    if (_state != 0) {
        // HUD: score, best, and the buddy's eyes watching the next obstacle
        d.setTextSize(1);
        char buf[16];
        snprintf(buf, sizeof buf, "%d", _score);
        bool flash = now < _happyUntil && _happyUntil - now > 300 && (now / 90) & 1;
        if (!flash) { d.setCursor(2, 1); d.print(buf); }
        snprintf(buf, sizeof buf, "HI %d", max(_hiScore, _score));
        d.setCursor(SCREEN_W - 2 - strlen(buf) * 6, 1); d.print(buf);

        Eyes mood = Eyes::LOOK; float look = 0;
        float nearest = 999;
        for (const Obstacle& o : _obs) if (o.active && !o.passed && o.x - DINO_X < nearest) nearest = o.x - DINO_X;
        if (nearest < 120) look = 1;
        if (_state == 2) mood = Eyes::DIZZY;
        else if (now < _happyUntil) mood = _happyUntil - now > 300 ? Eyes::STARS : Eyes::HAPPY;
        else if (nearest > 6 && nearest < 34 + _speed * 4 && !_isJumping) mood = Eyes::WORRIED;
        drawEyes(d, 64, 4, mood, look);
        _pops.draw(_dm);
    }
    _shake.apply(d);

    if (_state == 0) {
        char b[16]; snprintf(b, sizeof b, "BEST %d", _hiScore);
        drawReady(_dm, "DINO RUN", _hiScore ? b : nullptr, _t0, 1, 29);
    } else if (_state == 2 && now - _t0 > 350) {
        char b[16]; snprintf(b, sizeof b, "BEST %d", _hiScore);
        drawGameOver(_dm, "GAME OVER", _score, b, _newBest, _t0 + 350);
    }
}
