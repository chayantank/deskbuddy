#pragma once
// ============================================================================
// DeskBuddy — India Info App
// Real data from the Pi feed service (server/feed.py): IBJA gold, Nifty/Sensex,
// India news headlines and an Indian quote. One small HTTP request on the LAN.
// ============================================================================
#include <Arduino.h>
#include <ArduinoJson.h>
#include "display_manager.h"
#include "storage.h"
#include "touch_input.h"
#include "ui_kit.h"

enum class InfoType {
    GOLD,
    MARKETS,
    MARKETS_MORE,
    NEWS_INDIA,
    NEWS_TOP,
    NEWS_BUSINESS,
    NEWS_SPORTS,
    NEWS_TECH,
    QUOTE,
    COUNT
};

class AppWorldInfo {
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

    InfoType _type = InfoType::GOLD;
    JsonDocument _feed;                // last good feed
    bool _haveFeed = false;
    bool _lastFetchFailed = false;
    unsigned long _lastFetch = 0;

    // News: which headline, and which 4-line window of it
    int _headline = 0;
    int _lineOffset = 0;
    unsigned long _pageTimer = 0;

    unsigned long _enterAt = 0, _pageAt = 0, _scrollAt = 0;   // animations
    UI::Tween _dot;
    UI::Roll _big, _idx[2];   // numbers that roll when the feed changes them

    bool _wantFetch = true;
    void _poll();
    void _header(const char* title, const char* right = nullptr);
    void _renderGold();
    void _renderMarkets();
    void _renderMarketsMore();
    void _renderNews(const char* key, const char* title);
    void _renderQuote();
    int _wrap(const char* text, String* lines, int maxLines);
    void _drawChange(int y, float chg, float pct, int decimals);
};
