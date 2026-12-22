// ============================================================================
// DeskBuddy — Flappy Buddy Implementation (1-Tap Arcade)
// ============================================================================
#include "game_flappy.h"
#include "easing.h"

using namespace GameFx;

static const int BIRD_X = 26, GROUND = 60, PIPE_W = 12, SPACING = 70;
static const float GRAVITY = 0.3f, FLAP_V = -3.2f, MAX_FALL = 4.5f;

void GameFlappy::drawBird(Adafruit_SSD1306& d, int x, int y, float vel, bool wingUp, int eye) {
    d.fillRoundRect(x - 5, y - 4, 10, 8, 3, SSD1306_WHITE);
    // beak tilts with the fall
    int by = vel > 2.5f ? 1 : vel < -1.5f ? -1 : 0;
    d.drawFastHLine(x + 5, y + by, 2, SSD1306_WHITE);
    d.drawPixel(x + 5, y + by + 1, SSD1306_WHITE);
    // eye
    if (eye == 2) {
        d.drawLine(x, y - 3, x + 2, y - 1, SSD1306_BLACK); d.drawLine(x, y - 1, x + 2, y - 3, SSD1306_BLACK);
    } else {
        d.fillRect(x + 1, y - 3, 2, eye == 1 ? 3 : 2, SSD1306_BLACK);
        if (eye == 1) d.drawLine(x, y - 5, x + 3, y - 4, SSD1306_WHITE);   // worried brow
    }
    // wing: black notch + white flap above or below the body
    d.drawFastHLine(x - 4, y, 4, SSD1306_BLACK);
    if (wingUp) { d.drawLine(x - 4, y - 1, x - 7, y - 5, SSD1306_WHITE); d.drawLine(x - 3, y - 1, x - 6, y - 5, SSD1306_WHITE); }
    else { d.drawLine(x - 4, y + 1, x - 6, y + 4, SSD1306_WHITE); d.drawLine(x - 3, y + 1, x - 5, y + 4, SSD1306_WHITE); }
}

void GameFlappy::drawPipe(Adafruit_SSD1306& d, int x, int gapY, int gapH, int groundY) {
    int bot = gapY + gapH;
    // outlined trunks with a highlight stripe, solid caps
    d.drawFastVLine(x, 0, gapY - 3, SSD1306_WHITE);
    d.drawFastVLine(x + PIPE_W - 1, 0, gapY - 3, SSD1306_WHITE);
    for (int y = (gapY - 4) & ~1; y >= 0; y -= 2) d.drawPixel(x + 3, y, SSD1306_WHITE);
    d.fillRoundRect(x - 2, gapY - 5, PIPE_W + 4, 5, 1, SSD1306_WHITE);
    d.drawFastVLine(x, bot + 4, groundY - bot - 4, SSD1306_WHITE);
    d.drawFastVLine(x + PIPE_W - 1, bot + 4, groundY - bot - 4, SSD1306_WHITE);
    for (int y = (bot + 6) & ~1; y < groundY; y += 2) d.drawPixel(x + 3, y, SSD1306_WHITE);
    d.fillRoundRect(x - 2, bot, PIPE_W + 4, 5, 1, SSD1306_WHITE);
}

GameFlappy::GameFlappy(DisplayManager* dm, Storage* storage, FaceRenderer* face)
    : _dm(dm), _storage(storage), _face(face) {
}

void GameFlappy::onEnter() {
    if (_storage) _highScore = _storage->getFlappyHighScore();
    _resetGame();
}

void GameFlappy::_resetGame() {
    _birdY = 30.0f;
    _birdVel = 0.0f;
    _score = 0;
    _newBest = false;
    _state = State::READY;
    _t0 = millis();
    _fx.clear(); _pops.clear();
    _spawnPipe(0, SCREEN_W + 30, 30);
    _spawnPipe(1, SCREEN_W + 30 + SPACING, _pipes[0].gapY);
}

// Gap shrinks from 32 to 22 px as the score climbs, and never jumps too far from the last one
void GameFlappy::_spawnPipe(int idx, float x, int prevGapY) {
    Pipe& p = _pipes[idx];
    p.x = x;
    p.gapH = max(22, 32 - _score / 3);
    int lo = max(7, prevGapY - 18), hi = min(GROUND - 6 - p.gapH, prevGapY + 18);
    p.gapY = random(lo, hi + 1);
    p.passed = false;
}

float GameFlappy::_pipeSpeed() const { return min(1.5f + _score * 0.04f, 2.4f); }

void GameFlappy::handleTouch(TouchEvent event) {
    if (event != TouchEvent::TAP) return;
    if (_state == State::GAME_OVER) {
        if (millis() - _t0 > 400 + 550) { _resetGame(); _state = State::PLAYING; _t0 = millis(); }
        else return;
    } else if (_state == State::READY) {
        _state = State::PLAYING;
        _t0 = millis();
    }
    _birdVel = FLAP_V;
    _flapAt = millis();
    _fx.add(BIRD_X - 6, _birdY + 2, -0.8f, 0.3f, 10, PKind::PLUS);   // a feather or two
    if (random(2)) _fx.add(BIRD_X - 5, _birdY + 3, -0.5f, 0.6f, 9);
}

void GameFlappy::_crash() {
    _state = State::GAME_OVER;
    _t0 = millis();
    _shake.kick(3, 260);
    _fx.burst(BIRD_X + 3, _birdY, 9, 2.0f, PKind::SPARK);
    _fx.burst(BIRD_X, _birdY, 5, 1.2f, PKind::PLUS, 0.8f);
    if (_birdVel < 0) _birdVel = 0;
    if (_score > _highScore) {
        _highScore = _score;
        _newBest = true;
        if (_storage) _storage->setFlappyHighScore(_highScore);
    }
    if (_face) _face->onGameOver();
}

void GameFlappy::update() {
    _fx.update(0.08f);
    if (_state == State::READY) { _scroll += 0.6f; return; }   // world idles past while waiting

    // After a crash the buddy tumbles to the ground
    if (_state == State::GAME_OVER) {
        if (_birdY < GROUND - 4) {
            _birdVel = min(_birdVel + GRAVITY, MAX_FALL);
            _birdY = min(_birdY + _birdVel, (float)GROUND - 4);
            if (_birdY >= GROUND - 4) _fx.burst(BIRD_X, GROUND - 1, 5, 1.0f, PKind::DOT, 1.0f);
        }
        return;
    }

    _birdVel = min(_birdVel + GRAVITY, MAX_FALL);
    _birdY += _birdVel;
    if (_birdY < 4.0f) { _birdY = 4.0f; _birdVel = 0; }
    if (_birdY > GROUND - 4) { _birdY = GROUND - 4; _crash(); return; }

    float sp = _pipeSpeed();
    _scroll += sp;
    for (int i = 0; i < 2; i++) {
        Pipe& p = _pipes[i];
        p.x -= sp;
        if (!p.passed && p.x + PIPE_W < BIRD_X - 4) {
            p.passed = true;
            _score++;
            _scoreAt = millis();
            _pops.show(BIRD_X, (int)_birdY - 12, "+1");
            if (_score % 10 == 0) _fx.burst(64, 8, 10, 1.8f, PKind::SPARK);
        }
        if (p.x < -PIPE_W - 4) _spawnPipe(i, _pipes[1 - i].x + SPACING, _pipes[1 - i].gapY);
        // Bird is about 10x8 around (BIRD_X, birdY); forgive the rounded corners by a pixel
        if (BIRD_X + 4 > p.x - 1 && BIRD_X - 4 < p.x + PIPE_W + 1 &&
            (_birdY - 3 < p.gapY || _birdY + 3 > p.gapY + p.gapH)) { _crash(); return; }
    }
}

void GameFlappy::render() {
    if (!_dm) return;
    Adafruit_SSD1306& d = _dm->display();
    unsigned long now = millis();

    // Far skyline drifts at a third of the speed (dotted so it stays in the background)
    int sx = (int)(_scroll / 3);
    static const uint8_t H[8] = { 8, 13, 6, 10, 15, 7, 11, 5 };
    for (int i = 0; i < 9; i++) {
        int bx = i * 18 - sx % 18, h = H[(i + sx / 18) & 7];
        for (int y = GROUND - h; y < GROUND; y += 2) { d.drawPixel(bx, y, SSD1306_WHITE); d.drawPixel(bx + 12, y, SSD1306_WHITE); }
        for (int x = bx; x <= bx + 12; x += 2) d.drawPixel(x, GROUND - h, SSD1306_WHITE);
    }

    for (const Pipe& p : _pipes) if (p.x < SCREEN_W && p.x > -PIPE_W - 4) {
        int x = (int)p.x;
        d.fillRect(x - 2, 0, PIPE_W + 4, GROUND, SSD1306_BLACK);   // pipes hide the skyline
        drawPipe(d, x, p.gapY, p.gapH, GROUND);
    }

    // Ground with scrolling hatch
    d.drawFastHLine(0, GROUND, SCREEN_W, SSD1306_WHITE);
    int go = (int)_scroll % 4;
    for (int x = -go; x < SCREEN_W; x += 4) d.drawLine(x, SCREEN_H - 1, x + 2, GROUND + 1, SSD1306_WHITE);

    // The buddy: hovers on Ready, worried when a pipe edge is close, dizzy after a crash
    int by = (int)_birdY;
    if (_state == State::READY) by = 30 + (int)roundf(sinf(now / 220.0f) * 3);
    bool wingUp = _state == State::READY ? (now / 140) & 1 : now - _flapAt < 140;
    int eye = 0;
    if (_state == State::GAME_OVER) eye = 2;
    else if (_state == State::PLAYING)
        for (const Pipe& p : _pipes)
            if (p.x - BIRD_X < 26 && p.x + PIPE_W > BIRD_X - 4 && (_birdY - 4 - p.gapY < 4 || p.gapY + p.gapH - _birdY - 4 < 4)) eye = 1;
    drawBird(d, BIRD_X, by, _state == State::READY ? 0 : _birdVel, wingUp, eye);
    _fx.draw(d);

    if (_state != State::READY) {
        char buf[8]; snprintf(buf, sizeof buf, "%d", _score);
        int bump = now - _scoreAt < 200 ? (int)roundf(3 * sinf((now - _scoreAt) / 200.0f * PI)) : 0;
        haloText(_dm, buf, (SCREEN_W - strlen(buf) * 12) / 2, 3 - bump, 2);
        _pops.draw(_dm);
    }
    _shake.apply(d);

    char b[16]; snprintf(b, sizeof b, "BEST %d", _highScore);
    if (_state == State::READY) drawReady(_dm, "FLAPPY", _highScore ? b : nullptr, _t0, 4, 52);
    else if (_state == State::GAME_OVER && now - _t0 > 400)
        drawGameOver(_dm, "GAME OVER", _score, b, _newBest, _t0 + 400);
}
