#pragma once
// ============================================================================
// DeskBuddy — Stack Tower Game (1-Tap Precision Arcade)
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"
#include "storage.h"
#include "face_renderer.h"
#include "touch_input.h"
#include "game_fx.h"

class GameStack {
public:
    GameStack(DisplayManager* dm, Storage* storage, FaceRenderer* face);

    void onEnter();
    void update();
    void render();
    void handleTouch(TouchEvent event);

    // Block art shared with the games list preview; layer picks solid or striped
    static void drawBlock(Adafruit_SSD1306& d, int x, int y, int w, int layer);

private:
    DisplayManager* _dm = nullptr;
    Storage* _storage = nullptr;
    FaceRenderer* _face = nullptr;

    enum class State { READY, PLAYING, GAME_OVER };
public:
    bool isPlaying() const { return _state == State::PLAYING; }
private:
    State _state = State::READY;
    unsigned long _t0 = 0;        // when the current state began
    unsigned long _landAt = 0;    // last placement (flash + bump)
    unsigned long _perfectAt = 0;

    struct Block { float x, w; };
    static const int MAX_STACK = 12;
    Block _stack[MAX_STACK];      // the newest MAX_STACK layers
    int _stackHeight = 0;         // layers kept in _stack
    int _layers = 0;              // total layers built (for the camera and stripes)
    float _cam = 0;               // smooth camera lift in px

    float _currX = 0;
    float _currW = 40;
    float _dir = 1.0f;
    int _combo = 0;

    struct Debris { float x, y, w, vy; bool on; };
    Debris _debris[2];

    int _score = 0;
    int _highScore = 0;
    bool _newBest = false;

    GameFx::Particles _fx;
    GameFx::Shake _shake;
    GameFx::Pops _pops;

    float _speed() const;
    int _layerY(int layer) const;
    void _resetGame();
    void _placeBlock();
    void _drop(float x, float w, int layer);
};
