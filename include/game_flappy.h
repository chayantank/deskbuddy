#pragma once
// ============================================================================
// DeskBuddy — Flappy Buddy Game (1-Tap Arcade)
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"
#include "storage.h"
#include "face_renderer.h"
#include "touch_input.h"
#include "game_fx.h"

class GameFlappy {
public:
    GameFlappy(DisplayManager* dm, Storage* storage, FaceRenderer* face);

    void onEnter();
    void update();
    void render();
    void handleTouch(TouchEvent event);

    // Art shared with the games list preview
    static void drawBird(Adafruit_SSD1306& d, int x, int y, float vel, bool wingUp, int eye);   // eye: 0 look, 1 worried, 2 dizzy
    static void drawPipe(Adafruit_SSD1306& d, int x, int gapY, int gapH, int groundY);

private:
    DisplayManager* _dm = nullptr;
    Storage* _storage = nullptr;
    FaceRenderer* _face = nullptr;

    enum class State { READY, PLAYING, GAME_OVER };
public:
    bool isPlaying() const { return _state == State::PLAYING; }
private:
    State _state = State::READY;
    unsigned long _t0 = 0;       // when the current state began
    unsigned long _flapAt = 0;   // wing stays up briefly after a flap
    unsigned long _scoreAt = 0;  // score number bumps when it changes

    float _birdY = 30.0f;
    float _birdVel = 0.0f;
    float _scroll = 0;           // px scrolled, for ground + skyline

    struct Pipe {
        float x;
        int gapY;
        int gapH;
        bool passed;
    };
    Pipe _pipes[2];

    int _score = 0;
    int _highScore = 0;
    bool _newBest = false;

    GameFx::Particles _fx;
    GameFx::Shake _shake;
    GameFx::Pops _pops;

    float _pipeSpeed() const;
    void _resetGame();
    void _spawnPipe(int idx, float x, int prevGapY);
    void _crash();
};
