// ============================================================================
// DeskBuddy — Weather App Implementation
// ============================================================================
#include "app_weather.h"
#include "config.h"
#include <WiFi.h>
#include "net_fetch.h"
#include <ArduinoJson.h>
#include "icons.h"

void AppWeather::begin(DisplayManager* dm, Storage* storage, FaceRenderer* face) {
    _dm = dm;
    _storage = storage;
    _face = face;
}

struct WeatherCity { const char* name; float lat, lon; };
#ifdef WEATHER_CITIES
static const WeatherCity CITIES[] = { WEATHER_CITIES };
static const int NUM_CITIES = sizeof(CITIES) / sizeof(CITIES[0]);
#else
static const WeatherCity* CITIES = nullptr;
static const int NUM_CITIES = 0;
#endif

int AppWeather::_cityCount() const { return NUM_CITIES ? min(NUM_CITIES, MAX_CITIES) : 1; }

void AppWeather::_cityInfo(int i, String& name, float& lat, float& lon) const {
    if (NUM_CITIES) { name = CITIES[i].name; lat = CITIES[i].lat; lon = CITIES[i].lon; return; }
    name = _storage ? _storage->getCityName() : String("");   // the city from the setup portal
    lat = _storage ? _storage->getLatitude() : 0;
    lon = _storage ? _storage->getLongitude() : 0;
}

void AppWeather::onEnter() {
    _viewMode = 0;
    _city = 0;
    backgroundUpdate();
}

void AppWeather::onExit() {
}

void AppWeather::update() {
    // nothing needed per frame
}

void AppWeather::backgroundUpdate() {
    bool ok; const char* body;
    if (_fetchCity >= 0 && NetFetch::take(FetchOwner::WEATHER, ok, body)) {
        if (ok) _parse(_data[_fetchCity], body);
        if (_forceCity == _fetchCity) _forceCity = -1;
        _fetchCity = -1;
    }
    if (NetFetch::pending(FetchOwner::WEATHER) || WiFi.status() != WL_CONNECTED) return;
    int pick = _forceCity;
    for (int i = 0; pick < 0 && i < _cityCount(); i++)
        if (!_data[i].lastFetch || millis() - _data[i].lastFetch > (_data[i].isValid ? WEATHER_REFRESH_MS : 60000UL)) pick = i;
    if (pick < 0) return;
    // Through the Pi feed: plain HTTP on the LAN (fast) instead of TLS to Open-Meteo from the chip
    String name; float lat, lon;
    _cityInfo(pick, name, lat, lon);
    String url = String(FEED_BASE "/weather?lat=") + String(lat, 4) + "&lon=" + String(lon, 4);
    // 4 s: the Pi may need a moment if its cache is cold
    if (NetFetch::start(FetchOwner::WEATHER, url.c_str(), 4000)) {
        _fetchCity = pick;
        _data[pick].lastFetch = millis();   // also rate-limits retries when the Pi is down
    }
}

// Tap: city 1 now -> city 1 forecast -> city 2 now -> ... ; check = refresh this city
void AppWeather::handleTouch(TouchEvent event) {
    if (event == TouchEvent::TAP) {
        if (_viewMode == 0) _viewMode = 1;
        else { _viewMode = 0; _city = (_city + 1) % _cityCount(); }
    } else if (event == TouchEvent::LONG_PRESS) {
        _forceCity = _city;
    }
}

void AppWeather::render() {
    if (!_dm) return;
    
    if (!_data[_city].isValid) {
        _dm->drawCenteredText(_fetchCity == _city ? "Loading..." : "No Data", 24, 1);
        if (WiFi.status() != WL_CONNECTED) {
            _dm->drawCenteredText("WiFi Disconnected", 40, 1);
        } else {
            _dm->drawCenteredText("\xFB retry", 40, 1);
        }
        return;
    }
    
    if (_viewMode == 0) {
        _renderCurrent();
    } else {
        _renderForecast();
    }
    
    // Page dots: two per city (now, forecast)
    Adafruit_SSD1306& d = _dm->display();
    int pages = _cityCount() * 2, page = _city * 2 + _viewMode;
    int x0 = SCREEN_W / 2 - (pages - 1) * 3;
    for (int i = 0; i < pages; i++) {
        if (i == page) d.fillRect(x0 + i * 6 - 1, 61, 3, 3, SSD1306_WHITE);
        else d.drawPixel(x0 + i * 6, 62, SSD1306_WHITE);
    }
}

void AppWeather::_renderCurrent() {
    Adafruit_SSD1306& d = _dm->display();
    d.setTextSize(1);
    const WeatherData& w = _data[_city];
    String header; float lat, lon;
    _cityInfo(_city, header, lat, lon);
    if (header.length() == 0) header = "WEATHER";
    header.toUpperCase();
    d.setCursor(0, 1);
    d.print(header.substring(0, 21));
    d.drawFastHLine(0, 10, SCREEN_W, SSD1306_WHITE);

    d.drawBitmap(2, 15, _getIconForCode(w.weatherCode), 16, 16, SSD1306_WHITE);
    d.setTextSize(2);
    d.setCursor(24, 15);
    d.print(w.temp);
    d.print((char)248);   // degree sign (code page 437)
    d.setTextSize(1);

    char buf[24];
    snprintf(buf, sizeof(buf), "feels %d%c", w.feels, (char)248);
    d.setCursor(SCREEN_W - _dm->iconTextWidth(buf), 14);
    d.print(buf);
    snprintf(buf, sizeof(buf), "hum %d%%", w.hum);
    d.setCursor(SCREEN_W - _dm->iconTextWidth(buf), 24);
    d.print(buf);

    d.setCursor(0, 35);
    d.print(_conditionName(w.weatherCode));
    snprintf(buf, sizeof(buf), "%dkm/h", w.wind);
    d.setCursor(SCREEN_W - _dm->iconTextWidth(buf), 35);
    d.print(buf);

    if (w.aqi >= 0) {   // India AQI; inverted when Poor or worse so it stands out
        snprintf(buf, sizeof(buf), "AQI %d %s", w.aqi, w.aqiCat);
        bool bad = w.aqi > 200;
        if (bad) d.fillRoundRect(0, 45, SCREEN_W, 11, 2, SSD1306_WHITE);
        _dm->printIconText((SCREEN_W - _dm->iconTextWidth(buf)) / 2, 47, buf, bad ? SSD1306_BLACK : SSD1306_WHITE);
    }
}

void AppWeather::_renderForecast() {
    Adafruit_SSD1306& d = _dm->display();
    d.setTextSize(1);
    d.setCursor(0, 1);
    const WeatherData& w = _data[_city];
    String name; float lat, lon;
    _cityInfo(_city, name, lat, lon);
    name.toUpperCase();
    d.print(name.substring(0, 12));
    d.setCursor(SCREEN_W - 48, 1);
    d.print("3-DAY");
    d.drawFastHLine(0, 10, SCREEN_W, SSD1306_WHITE);

    for (int i = 0; i < 3; i++) {
        int cx = 21 + i * 43;   // column centre
        char buf[12];
        d.setCursor(cx - _dm->iconTextWidth(w.day[i]) / 2, 13);
        d.print(w.day[i]);
        d.drawBitmap(cx - 8, 22, _getIconForCode(w.dailyCode[i]), 16, 16, SSD1306_WHITE);
        snprintf(buf, sizeof(buf), "%d/%d", w.minTemp[i], w.maxTemp[i]);
        d.setCursor(cx - _dm->iconTextWidth(buf) / 2, 40);
        d.print(buf);
        if (w.rain[i] >= 20) {
            snprintf(buf, sizeof(buf), "%d%%", w.rain[i]);
            d.setCursor(cx - _dm->iconTextWidth(buf) / 2, 49);
            d.print(buf);
        }
    }
}

void AppWeather::_parse(WeatherData& w, const char* body) {
    JsonDocument doc;
    if (!deserializeJson(doc, body)) {
        w.temp = doc["t"] | 0;
        w.feels = doc["feels"] | 0;
        w.hum = doc["hum"] | 0;
        w.wind = doc["wind"] | 0;
        w.weatherCode = doc["code"] | -1;
        w.aqi = doc["aqi"] | -1;
        strlcpy(w.aqiCat, doc["aqi_cat"] | "", sizeof(w.aqiCat));
        JsonArray days = doc["days"];
        for (int i = 0; i < 3 && i < (int)days.size(); i++) {
            strlcpy(w.day[i], days[i]["day"] | "", sizeof(w.day[i]));
            w.minTemp[i] = days[i]["lo"] | 0;
            w.maxTemp[i] = days[i]["hi"] | 0;
            w.rain[i] = days[i]["rain"] | 0;
            w.dailyCode[i] = days[i]["code"] | -1;
        }
        w.isValid = true;
        if (_face && w.weatherCode <= 1) _face->onGoodWeather();
    }
}

const char* AppWeather::_conditionName(int code) {   // WMO weather codes
    if (code == 0) return "Clear";
    if (code <= 2) return "Partly cloudy";
    if (code == 3) return "Cloudy";
    if (code <= 48) return "Fog / haze";
    if (code <= 57) return "Drizzle";
    if (code <= 67) return "Rain";
    if (code <= 77) return "Snow";
    if (code <= 82) return "Showers";
    if (code <= 86) return "Snow showers";
    return "Thunderstorm";
}

const uint8_t* AppWeather::_getIconForCode(int code) {
    // WMO Weather interpretation codes
    if (code == 0) return weather_sun_16; // Clear
    if (code == 1 || code == 2) return weather_partcloud_16; // Partly cloudy
    if (code == 3) return weather_cloud_16; // Overcast
    if (code >= 45 && code <= 48) return weather_fog_16; // Fog
    if (code >= 51 && code <= 67) return weather_rain_16; // Drizzle/Rain
    if (code >= 71 && code <= 77) return weather_snow_16; // Snow
    if (code >= 80 && code <= 82) return weather_rain_16; // Showers
    if (code >= 85 && code <= 86) return weather_snow_16; // Snow showers
    if (code >= 95) return weather_storm_16; // Thunderstorm
    
    return weather_sun_16; // Default
}
