#pragma once
// ============================================================================
// DeskBuddy — Reaction Time Game
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"
#include "storage.h"
#include "face_renderer.h"
#include "touch_input.h"
#include "game_fx.h"

class GameReaction {
public:
    GameReaction(DisplayManager* dm, Storage* storage, FaceRenderer* face);

    void onEnter();
    void update();
    void render();
    void handleTouch(TouchEvent event);

private:
    DisplayManager* _dm;
    Storage* _storage;
    FaceRenderer* _face;

    int _state = 0; // 0=start, 1=waiting, 2=go!, 3=result, 4=too early
public:
    bool isPlaying() const { return _state == 1 || _state == 2; }
private:

    int _bestTime = 9999;
    int _lastTime = 0;
    bool _newBest = false;

    unsigned long _stateStartTime = 0;
    unsigned long _targetTime = 0;

    GameFx::Shake _shake;
    GameFx::Particles _fx;

    void _set(int state);
};
