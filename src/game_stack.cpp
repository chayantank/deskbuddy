// ============================================================================
// DeskBuddy — Stack Tower Implementation (1-Tap Arcade)
// ============================================================================
#include "game_stack.h"
#include "easing.h"

using namespace GameFx;

static const int BLOCK_H = 5, PITCH = 6, BASE_Y = 58, START_W = 44;

void GameStack::drawBlock(Adafruit_SSD1306& d, int x, int y, int w, int layer) {
    if (w < 1) return;
    if (layer % 2 == 0) { d.fillRoundRect(x, y, w, BLOCK_H, 1, SSD1306_WHITE); return; }
    d.drawRoundRect(x, y, w, BLOCK_H, 1, SSD1306_WHITE);   // striped layer
    for (int i = x + 2; i < x + w - 2; i += 3) d.drawFastVLine(i, y + 1, BLOCK_H - 2, SSD1306_WHITE);
}

GameStack::GameStack(DisplayManager* dm, Storage* storage, FaceRenderer* face)
    : _dm(dm), _storage(storage), _face(face) {
}

void GameStack::onEnter() {
    if (_storage) _highScore = _storage->getStackHighScore();
    _resetGame();
}

void GameStack::_resetGame() {
    _score = 0;
    _combo = 0;
    _newBest = false;
    _state = State::READY;
    _t0 = millis();
    _currW = START_W;
    _currX = 0;
    _dir = 1.0f;
    _cam = 0;
    _stack[0] = { (SCREEN_W - START_W) / 2.0f, (float)START_W };
    _stackHeight = 1;
    _layers = 1;
    for (auto& b : _debris) b.on = false;
    _fx.clear(); _pops.clear();
}

float GameStack::_speed() const { return min(1.4f + _score * 0.08f, 3.6f); }
int GameStack::_layerY(int layer) const { return BASE_Y - layer * PITCH + (int)_cam; }

void GameStack::handleTouch(TouchEvent event) {
    if (event != TouchEvent::TAP) return;
    if (_state == State::READY) { _state = State::PLAYING; _t0 = millis(); }
    else if (_state == State::PLAYING) _placeBlock();
    else if (millis() - _t0 > 500 + 550) { _resetGame(); _state = State::PLAYING; _t0 = millis(); }
}

void GameStack::_drop(float x, float w, int layer) {
    for (auto& b : _debris) if (!b.on) { b = { x, (float)_layerY(layer), w, -0.5f, true }; return; }
}

void GameStack::_placeBlock() {
    const Block prev = _stack[_stackHeight - 1];
    float diff = _currX - prev.x;
    float overlapW = prev.w - fabsf(diff);
    int layer = _layers;

    if (overlapW <= 1.0f) {
        // Missed: the whole block tumbles away
        _drop(_currX, _currW, layer);
        _state = State::GAME_OVER;
        _t0 = millis();
        _shake.kick(2, 250);
        if (_score > _highScore) {
            _highScore = _score;
            _newBest = true;
            if (_storage) _storage->setStackHighScore(_highScore);
        }
        if (_face) _face->onGameOver();
        return;
    }

    float newX, newW;
    int cy = _layerY(layer) + 2;
    if (fabsf(diff) <= 1.5f) {
        // Perfect: snap into place; three in a row grows the block back a little
        newX = prev.x; newW = prev.w;
        _combo++;
        if (_combo >= 3 && newW < START_W) { newW = min(newW + 4, (float)START_W); newX -= 2; }
        _perfectAt = millis();
        _pops.show((int)(newX + newW / 2), cy - 8, _combo >= 2 ? "COMBO" : "PERFECT");
        _fx.burst(newX, cy, 4, 1.4f, PKind::SPARK, 0.6f);
        _fx.burst(newX + newW, cy, 4, 1.4f, PKind::SPARK, 0.6f);
    } else {
        _combo = 0;
        newX = max(_currX, prev.x);
        newW = overlapW;
        // the overhang breaks off and falls
        if (diff > 0) _drop(newX + newW, _currW - newW, layer);
        else _drop(_currX, _currW - newW, layer);
        _fx.burst(diff > 0 ? newX + newW : newX, cy, 4, 1.0f, PKind::DOT, 0.4f);
    }

    if (_stackHeight >= MAX_STACK) {
        for (int i = 0; i < MAX_STACK - 1; i++) _stack[i] = _stack[i + 1];
        _stackHeight--;
    }
    _stack[_stackHeight++] = { newX, newW };
    _layers++;
    _score++;
    _landAt = millis();
    if (_score % 10 == 0) { _fx.burst(newX + newW / 2, cy, 12, 2.0f, PKind::SPARK, 1.0f); _pops.show(64, 24, "WOW!"); }

    // next block comes from the opposite side
    _currW = newW;
    _dir = (_layers & 1) ? 1.0f : -1.0f;
    _currX = _dir > 0 ? -_currW + 6 : SCREEN_W - 6;
}

void GameStack::update() {
    _fx.update(0.12f);
    for (auto& b : _debris) if (b.on) { b.vy += 0.35f; b.y += b.vy; if (b.y > SCREEN_H) b.on = false; }
    // Camera keeps the working layer around y 28
    float target = max(0, _layers * PITCH - 30);
    _cam += (target - _cam) * 0.15f;

    if (_state != State::PLAYING) {
        if (_state == State::READY) {   // attract: block glides back and forth
            _currX = (SCREEN_W - _currW) / 2 + sinf(millis() / 500.0f) * 34;
        }
        return;
    }
    _currX += _dir * _speed();
    if (_dir > 0 && _currX + _currW >= SCREEN_W + 4) { _currX = SCREEN_W + 4 - _currW; _dir = -1; }
    else if (_dir < 0 && _currX <= -4) { _currX = -4; _dir = 1; }
}

void GameStack::render() {
    if (!_dm) return;
    Adafruit_SSD1306& d = _dm->display();
    unsigned long now = millis();

    // Tower; the newest layer flashes hollow for a beat when it lands
    int first = _layers - _stackHeight;
    for (int i = 0; i < _stackHeight; i++) {
        int layer = first + i, y = _layerY(layer);
        if (y > SCREEN_H) continue;
        const Block& b = _stack[i];
        bool fresh = i == _stackHeight - 1 && now - _landAt < 90;
        if (fresh) d.drawRoundRect((int)b.x - 1, y - 1, (int)b.w + 2, BLOCK_H + 2, 1, SSD1306_WHITE);
        else drawBlock(d, (int)b.x, y, (int)b.w, i == _stackHeight - 1 ? 0 : layer);
    }

    // Eyes on the top block follow the moving one; worried when it is way off
    const Block& top = _stack[_stackHeight - 1];
    if (top.w >= 8) {
        int ty = _layerY(_layers - 1), cx = (int)(top.x + top.w / 2);
        float off = (_currX + _currW / 2) - cx;
        int look = _state == State::GAME_OVER ? 0 : off > 6 ? 1 : off < -6 ? -1 : 0;
        bool blink = now % 2900 < 110;
        for (int s = -1; s <= 1; s += 2) {
            int ex = cx + s * 3 + look;
            if (_state == State::GAME_OVER) { d.drawPixel(ex, ty + 1, SSD1306_BLACK); d.drawPixel(ex, ty + 3, SSD1306_BLACK);
                                              d.drawPixel(ex - 1, ty + 2, SSD1306_BLACK); d.drawPixel(ex + 1, ty + 2, SSD1306_BLACK); }
            else if (now - _perfectAt < 600) { d.drawPixel(ex - 1, ty + 2, SSD1306_BLACK); d.drawPixel(ex, ty + 1, SSD1306_BLACK); d.drawPixel(ex + 1, ty + 2, SSD1306_BLACK); }
            else if (blink) d.drawFastHLine(ex - 1, ty + 2, 2, SSD1306_BLACK);
            else d.fillRect(ex, ty + 1, 1 + (fabsf(off) > top.w ? 1 : 0), 3, SSD1306_BLACK);
        }
    }

    if (_state != State::GAME_OVER) {
        int y = _layerY(_layers);
        drawBlock(d, (int)_currX, y, (int)_currW, _layers);
        // drop guide: faint dots under the moving block's edges
        for (int gy = y + BLOCK_H + 1; gy < _layerY(_layers - 1); gy += 2) {
            d.drawPixel((int)_currX, gy, SSD1306_WHITE); d.drawPixel((int)(_currX + _currW) - 1, gy, SSD1306_WHITE);
        }
    }
    for (const auto& b : _debris) if (b.on) d.drawRoundRect((int)b.x, (int)b.y, max(1, (int)b.w), BLOCK_H, 1, SSD1306_WHITE);

    // Perfect ring ripples out
    if (now - _perfectAt < 260) {
        float p = (now - _perfectAt) / 260.0f;
        int g = 1 + (int)(p * 6), y = _layerY(_layers - 1);
        d.drawRoundRect((int)top.x - g, y - g, (int)top.w + 2 * g, BLOCK_H + 2 * g, 3, SSD1306_WHITE);
    }
    _fx.draw(d);

    if (_state != State::READY) {
        char buf[16]; snprintf(buf, sizeof buf, "%d", _score);
        int bump = now - _landAt < 180 ? (int)roundf(2 * sinf((now - _landAt) / 180.0f * PI)) : 0;
        haloText(_dm, buf, 3, 2 - bump, 2);
        if (_highScore) { snprintf(buf, sizeof buf, "BEST %d", max(_highScore, _score)); haloText(_dm, buf, SCREEN_W - 3 - strlen(buf) * 6, 2); }
        _pops.draw(_dm);
    }
    _shake.apply(d);

    char b[16]; snprintf(b, sizeof b, "BEST %d", _highScore);
    if (_state == State::READY) drawReady(_dm, "STACK", _highScore ? b : nullptr, _t0, 3, 36);
    else if (_state == State::GAME_OVER && now - _t0 > 500)
        drawGameOver(_dm, "TOWER DOWN", _score, b, _newBest, _t0 + 500);
}
