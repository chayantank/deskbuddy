#pragma once
// ============================================================================
// DeskBuddy — Settings App
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"
#include "storage.h"
#include "wifi_manager.h"
#include "touch_input.h"

#include "face_renderer.h"
#include "ui_kit.h"

class AppSettings {
public:
    void begin(DisplayManager* dm, Storage* storage, WifiManager* wifi, FaceRenderer* face = nullptr);
    
    void onEnter();
    void reloadValues();
    void onExit();
    void update();
    void render();
    void handleTouch(TouchEvent event);

private:
    DisplayManager* _dm = nullptr;
    Storage* _storage = nullptr;
    WifiManager* _wifi = nullptr;
    FaceRenderer* _face = nullptr;
    
    int _menuIndex = 0;
public:
    static const int NUM_SETTINGS = 11;
private:
    bool _autoCycle = false;
    int _armedRow = -1;              // destructive row waiting for a second press
    unsigned long _armedAt = 0;
    unsigned long _previewUntil = 0; // show the face full screen while previewing
    int _previewExprIndex = 0;
    
    // Setting values loaded on enter
    uint8_t _brightness = 3;
    bool _is24h = true;
    bool _isFlipped = false;
    uint8_t _eyeStyle = 0;
    uint32_t _sleepTimeout = 120000;
    
    // Animation: the selection pill springs between rows, the list glides to keep it in view
    UI::Tween _sel, _scroll;
    unsigned long _enterAt = 0, _changedAt = 0;
    const char* _rowLabel = "";
    const char* _label(int idx, char* buf, size_t n);   // sets _rowLabel, returns the value text
};
