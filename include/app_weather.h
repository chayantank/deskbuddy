#pragma once
// ============================================================================
// DeskBuddy — Weather App
// ============================================================================
#include <Arduino.h>
#include "display_manager.h"
#include "storage.h"
#include "face_renderer.h"
#include "touch_input.h"
#include "ui_kit.h"

// Filled from the Pi feed's /weather (Open-Meteo + India CPCB AQI), see server/feed.py
struct WeatherData {
    int temp = 0, feels = 0, hum = 0, wind = 0;
    int weatherCode = -1;
    int aqi = -1;                 // -1 = unknown
    char aqiCat[14] = "";
    char day[3][6] = {"", "", ""};
    int minTemp[3] = {0, 0, 0}, maxTemp[3] = {0, 0, 0}, rain[3] = {0, 0, 0};
    int dailyCode[3] = {-1, -1, -1};

    bool isValid = false;
    unsigned long lastFetch = 0;
    unsigned long okAt = 0;       // last successful fetch
};

class AppWeather {
public:
    void begin(DisplayManager* dm, Storage* storage, FaceRenderer* face);
    
    void onEnter();
    void onExit();
    void update();
    void render();
    void handleTouch(TouchEvent event);
    
    // Call every loop from main: collects finished fetches and starts stale ones
    void backgroundUpdate();
    void reloadCities();       // after the settings page changed the city list
    String cityList() const;   // the cities in use, in the NVS_KEY_CITIES format

private:
    DisplayManager* _dm = nullptr;
    Storage* _storage = nullptr;
    FaceRenderer* _face = nullptr;
    
    static const int MAX_CITIES = 4;
    WeatherData _data[MAX_CITIES];
    int _city = 0;        // which city is on screen
    int _fetchCity = -1;  // city of the request in flight
    int _forceCity = -1;  // refresh asked for with the check gesture
    int _viewMode = 0;    // 0 = current, 1 = forecast

    int _nCities = 0;
    char _cityName[MAX_CITIES][16] = {};
    float _cityLat[MAX_CITIES] = {}, _cityLon[MAX_CITIES] = {};
    int _cityCount() const { return _nCities; }
    void _cityInfo(int i, String& name, float& lat, float& lon) const;
    void _parse(WeatherData& w, const char* body);
    const char* _status(const char* normal) const;   // header right: refreshing dots / "old" / normal
    static const char* _conditionName(int code);

    unsigned long _enterAt = 0, _pageAt = 0;   // entrance animations
    int _shownPage = -1;
    UI::Tween _dot;
    UI::Roll _temp;
    void _renderCurrent(const char* name);
    void _renderForecast(const char* name);
};
