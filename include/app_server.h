#pragma once
// ============================================================================
// DeskBuddy — Pi Server Monitor App (Pironman 5 Stats)
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"
#include "storage.h"
#include "touch_input.h"

class AppServer {
public:
    void begin(DisplayManager* dm, Storage* storage);
    
    void onEnter();
    void onExit();
    void update();
    void render();
    void handleTouch(TouchEvent event);

private:
    DisplayManager* _dm = nullptr;
    Storage* _storage = nullptr;
    
    bool _isFetching = false;
    unsigned long _lastFetchTime = 0;
    const unsigned long REFRESH_INTERVAL_MS = 3000; // Auto refresh every 3 seconds
    int _page = 0;                                  // 0 = live stats, 1 = storage

    // From the Pi feed's /server (a cut-down copy of the Pi monitor's report)
    float _cpuTemp = 0.0f;
    int _cpuUsage = 0, _ramUsage = 0, _fanSpeed = 0, _uptimeH = 0;
    long _downloadBps = 0, _uploadBps = 0;
    static const int MAX_DISKS = 4;
    char _diskName[MAX_DISKS][6] = {};
    int _diskPct[MAX_DISKS] = {}, _diskCount = 0;
    bool _hasData = false;
    bool _lastFailed = false;

    void _bar(int x, int y, int w, int pct);
    void _fetchServerStats();
};
