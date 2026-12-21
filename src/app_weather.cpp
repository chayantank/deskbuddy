// ============================================================================
// DeskBuddy — Weather App Implementation
// ============================================================================
#include "app_weather.h"
#include "config.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "icons.h"

void AppWeather::begin(DisplayManager* dm, Storage* storage, FaceRenderer* face) {
    _dm = dm;
    _storage = storage;
    _face = face;
}

void AppWeather::onEnter() {
    _viewMode = 0;
    // Force fetch if invalid or old
    if (!_data.isValid || millis() - _data.lastFetch > WEATHER_REFRESH_MS) {
        _fetchWeather();
    }
}

void AppWeather::onExit() {
}

void AppWeather::update() {
    // nothing needed per frame
}

void AppWeather::backgroundUpdate() {
    if (WiFi.status() == WL_CONNECTED) {
        if (!_data.isValid || (millis() - _data.lastFetch > WEATHER_REFRESH_MS)) {
            _fetchWeather();
        }
    }
}

void AppWeather::handleTouch(TouchEvent event) {
    if (event == TouchEvent::TAP) {
        _viewMode = (_viewMode + 1) % 2; // Toggle between current and forecast
    } else if (event == TouchEvent::LONG_PRESS) {
        _fetchWeather(); // Force refresh
    }
}

void AppWeather::render() {
    if (!_dm) return;
    
    if (!_data.isValid) {
        _dm->drawCenteredText("No Data", 24, 1);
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
    
    // Pagination dots
    Adafruit_SSD1306& d = _dm->display();
    int startX = SCREEN_W / 2 - 4;
    d.drawPixel(startX, 60, _viewMode == 0 ? SSD1306_WHITE : SSD1306_BLACK);
    if (_viewMode == 0) d.fillCircle(startX, 60, 2, SSD1306_WHITE);
    
    d.drawPixel(startX + 8, 60, _viewMode == 1 ? SSD1306_WHITE : SSD1306_BLACK);
    if (_viewMode == 1) d.fillCircle(startX + 8, 60, 2, SSD1306_WHITE);
}


void AppWeather::_renderCurrent() {
    Adafruit_SSD1306& d = _dm->display();
    d.setTextSize(1);
    String header = _storage ? _storage->getCityName() : String("");
    if (header.length() == 0) header = "WEATHER";
    header.toUpperCase();
    d.setCursor(0, 1);
    d.print(header.substring(0, 21));
    d.drawFastHLine(0, 10, SCREEN_W, SSD1306_WHITE);

    d.drawBitmap(2, 15, _getIconForCode(_data.weatherCode), 16, 16, SSD1306_WHITE);
    d.setTextSize(2);
    d.setCursor(24, 15);
    d.print(_data.temp);
    d.print((char)248);   // degree sign (code page 437)
    d.setTextSize(1);

    char buf[24];
    snprintf(buf, sizeof(buf), "feels %d%c", _data.feels, (char)248);
    d.setCursor(SCREEN_W - _dm->iconTextWidth(buf), 14);
    d.print(buf);
    snprintf(buf, sizeof(buf), "hum %d%%", _data.hum);
    d.setCursor(SCREEN_W - _dm->iconTextWidth(buf), 24);
    d.print(buf);

    d.setCursor(0, 35);
    d.print(_conditionName(_data.weatherCode));
    snprintf(buf, sizeof(buf), "%dkm/h", _data.wind);
    d.setCursor(SCREEN_W - _dm->iconTextWidth(buf), 35);
    d.print(buf);

    if (_data.aqi >= 0) {   // India AQI; inverted when Poor or worse so it stands out
        snprintf(buf, sizeof(buf), "AQI %d %s", _data.aqi, _data.aqiCat);
        bool bad = _data.aqi > 200;
        if (bad) d.fillRoundRect(0, 45, SCREEN_W, 11, 2, SSD1306_WHITE);
        _dm->printIconText((SCREEN_W - _dm->iconTextWidth(buf)) / 2, 47, buf, bad ? SSD1306_BLACK : SSD1306_WHITE);
    }
}

void AppWeather::_renderForecast() {
    Adafruit_SSD1306& d = _dm->display();
    d.setTextSize(1);
    d.setCursor(0, 1);
    d.print("3-DAY FORECAST");
    d.drawFastHLine(0, 10, SCREEN_W, SSD1306_WHITE);

    for (int i = 0; i < 3; i++) {
        int cx = 21 + i * 43;   // column centre
        char buf[12];
        d.setCursor(cx - _dm->iconTextWidth(_data.day[i]) / 2, 13);
        d.print(_data.day[i]);
        d.drawBitmap(cx - 8, 22, _getIconForCode(_data.dailyCode[i]), 16, 16, SSD1306_WHITE);
        snprintf(buf, sizeof(buf), "%d/%d", _data.minTemp[i], _data.maxTemp[i]);
        d.setCursor(cx - _dm->iconTextWidth(buf) / 2, 40);
        d.print(buf);
        if (_data.rain[i] >= 20) {
            snprintf(buf, sizeof(buf), "%d%%", _data.rain[i]);
            d.setCursor(cx - _dm->iconTextWidth(buf) / 2, 49);
            d.print(buf);
        }
    }
}

// Through the Pi feed: plain HTTP on the LAN (fast) instead of TLS to Open-Meteo from the chip
void AppWeather::_fetchWeather() {
    if (WiFi.status() != WL_CONNECTED || !_storage) return;
    _isFetching = true;
    _data.lastFetch = millis();   // also rate-limits retries when the Pi is down
    HTTPClient http;
    http.setTimeout(4000);        // the Pi may need a moment if its cache is cold
    String url = String(FEED_BASE "/weather?lat=") + String(_storage->getLatitude(), 4) +
                 "&lon=" + String(_storage->getLongitude(), 4);
    if (http.begin(url) && http.GET() == HTTP_CODE_OK) {
        JsonDocument doc;
        if (!deserializeJson(doc, http.getStream())) {
            _data.temp = doc["t"] | 0;
            _data.feels = doc["feels"] | 0;
            _data.hum = doc["hum"] | 0;
            _data.wind = doc["wind"] | 0;
            _data.weatherCode = doc["code"] | -1;
            _data.aqi = doc["aqi"] | -1;
            strlcpy(_data.aqiCat, doc["aqi_cat"] | "", sizeof(_data.aqiCat));
            JsonArray days = doc["days"];
            for (int i = 0; i < 3 && i < (int)days.size(); i++) {
                strlcpy(_data.day[i], days[i]["day"] | "", sizeof(_data.day[i]));
                _data.minTemp[i] = days[i]["lo"] | 0;
                _data.maxTemp[i] = days[i]["hi"] | 0;
                _data.rain[i] = days[i]["rain"] | 0;
                _data.dailyCode[i] = days[i]["code"] | -1;
            }
            _data.isValid = true;
            if (_face && _data.weatherCode <= 1) _face->onGoodWeather();
        }
    }
    http.end();
    _isFetching = false;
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
