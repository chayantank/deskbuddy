#pragma once
// ============================================================================
// DeskBuddy — Dino Runner Game
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"
#include "storage.h"
#include "face_renderer.h"
#include "touch_input.h"
#include "game_fx.h"

class GameDino {
public:
    GameDino(DisplayManager* dm, Storage* storage, FaceRenderer* face);

    void onEnter();
    void update();
    void render();
    void handleTouch(TouchEvent event);

    bool isGameOver() const { return _state == 2; }
    bool isPlaying() const { return _state == 1; }

    // Art shared with the games list preview
    static void drawDino(Adafruit_SSD1306& d, int x, int y, int frame);   // 0,1 run, 2 jump, 3 dead
    static void drawCactus(Adafruit_SSD1306& d, int x, int groundY, int kind);

private:
    DisplayManager* _dm;
    Storage* _storage;
    FaceRenderer* _face;

    int _state = 0; // 0 = start, 1 = playing, 2 = game over

    int _score = 0;
    int _hiScore = 0;
    bool _newBest = false;
    unsigned long _t0 = 0;        // when the current state began
    unsigned long _happyUntil = 0;

    float _dist = 0;              // px run this game
    float _dinoY = 0;
    float _dinoVY = 0;
    bool _isJumping = false;
    int _frame = 0;               // frames since start, drives the run cycle

    struct Obstacle {
        float x;
        int type; // 0,1 cactus (single, double), 2 low bird, 3 high bird
        bool active, passed;
    };
    static const int MAX_OBSTACLES = 3;
    Obstacle _obs[MAX_OBSTACLES];
    float _speed = 0;
    float _nextGap = 0;           // px until the next spawn
    float _cloudX[2] = {40, 100};

    GameFx::Particles _fx;
    GameFx::Shake _shake;
    GameFx::Pops _pops;

    void _start();
    void _spawnObstacle(int index);
    bool _hit(const Obstacle& o) const;
    void _gameOver();
};
