// ============================================================================
// DeskBuddy — Weather App Implementation
// ============================================================================
#include "app_weather.h"
#include "config.h"
#include <WiFi.h>
#include "net_fetch.h"
#include <ArduinoJson.h>
#include "ui_kit.h"

void AppWeather::begin(DisplayManager* dm, Storage* storage, FaceRenderer* face) {
    _dm = dm;
    _storage = storage;
    _face = face;
    reloadCities();
}

struct WeatherCity { const char* name; float lat, lon; };
#ifdef WEATHER_CITIES
static const WeatherCity CITIES[] = { WEATHER_CITIES };
static const int NUM_CITIES = sizeof(CITIES) / sizeof(CITIES[0]);
#else
static const WeatherCity* CITIES = nullptr;
static const int NUM_CITIES = 0;
#endif

// Cities: the settings page list, else WEATHER_CITIES from local_config.h, else the portal city
void AppWeather::reloadCities() {
    _nCities = 0;
    String list = _storage ? _storage->getCities() : String("");
    int from = 0;
    while (list.length() && from < (int)list.length() && _nCities < MAX_CITIES) {
        int end = list.indexOf(';', from); if (end < 0) end = list.length();
        String item = list.substring(from, end);
        int c1 = item.indexOf(','), c2 = item.lastIndexOf(',');
        if (c1 > 0 && c2 > c1) {
            strlcpy(_cityName[_nCities], item.substring(0, c1).c_str(), sizeof(_cityName[0]));
            _cityLat[_nCities] = item.substring(c1 + 1, c2).toFloat();
            _cityLon[_nCities] = item.substring(c2 + 1).toFloat();
            _nCities++;
        }
        from = end + 1;
    }
    if (!_nCities) {
        for (int i = 0; i < NUM_CITIES && i < MAX_CITIES; i++) {
            strlcpy(_cityName[i], CITIES[i].name, sizeof(_cityName[0]));
            _cityLat[i] = CITIES[i].lat; _cityLon[i] = CITIES[i].lon;
        }
        _nCities = min(NUM_CITIES, MAX_CITIES);
    }
    if (!_nCities && _storage) {
        strlcpy(_cityName[0], _storage->getCityName().c_str(), sizeof(_cityName[0]));
        _cityLat[0] = _storage->getLatitude(); _cityLon[0] = _storage->getLongitude();
        _nCities = 1;
    }
    for (int i = 0; i < MAX_CITIES; i++) _data[i] = WeatherData();
    _city = 0; _viewMode = 0; _fetchCity = -1; _forceCity = -1;
}

String AppWeather::cityList() const {
    String out;
    for (int i = 0; i < _nCities; i++)
        out += String(i ? ";" : "") + _cityName[i] + "," + String(_cityLat[i], 4) + "," + String(_cityLon[i], 4);
    return out;
}

void AppWeather::_cityInfo(int i, String& name, float& lat, float& lon) const {
    name = _cityName[i]; lat = _cityLat[i]; lon = _cityLon[i];
}

void AppWeather::onEnter() {
    _enterAt = _pageAt = millis();
    _shownPage = 0; _dot.snap(0);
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
    if (NetFetch::take(FetchOwner::WEATHER, ok, body) && _fetchCity >= 0) {   // -1: city list changed meanwhile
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

// ---------------------------------------------------------------- icons ---
// Procedural, animated weather icons, about 18 x 18 around (cx, cy)

static void cloudShape(Adafruit_SSD1306& d, int cx, int cy, int g, uint16_t c) {
    d.fillCircle(cx - 4, cy + 1, 3 + g, c);
    d.fillCircle(cx + 1, cy - 1, 4 + g, c);
    d.fillCircle(cx + 5, cy + 1, 3 + g, c);
    d.fillRect(cx - 4, cy + 1 - g, 10, 4 + 2 * g, c);
}

static void cloud(Adafruit_SSD1306& d, int cx, int cy) {   // outlined, hides what is behind it
    cloudShape(d, cx, cy, 1, SSD1306_BLACK);
    cloudShape(d, cx, cy, 0, SSD1306_WHITE);
    cloudShape(d, cx, cy, -1, SSD1306_BLACK);
}

static void sun(Adafruit_SSD1306& d, int cx, int cy, int core, int r0, int r1) {
    unsigned long t = millis();
    float spin = t / 5200.0f * (PI / 4);   // one ray-step every 5 s: slow, never flickers
    float breathe = sinf(t / 700.0f);
    d.fillCircle(cx, cy, core, SSD1306_WHITE);
    for (int i = 0; i < 8; i++) {
        float a = spin + i * PI / 4;
        int len = r1 + ((i & 1) ? (breathe > 0.3f ? 1 : 0) : 0);
        d.drawLine(cx + lroundf(cosf(a) * r0), cy + lroundf(sinf(a) * r0),
                   cx + lroundf(cosf(a) * len), cy + lroundf(sinf(a) * len), SSD1306_WHITE);
    }
}

static int drift(unsigned long period, float amp) { return (int)lroundf(sinf(millis() * 2 * PI / period) * amp); }

static void weatherIcon(Adafruit_SSD1306& d, int code, int cx, int cy) {
    unsigned long t = millis();
    if (code <= 0) { sun(d, cx, cy, 4, 6, 8); return; }
    if (code <= 2) {   // partly cloudy
        sun(d, cx - 3, cy - 3, 3, 5, 7);
        cloud(d, cx + 2 + drift(5000, 1.2f), cy + 3);
        return;
    }
    if (code == 3) {
        cloud(d, cx + 3 + drift(6000, 1.2f), cy - 3);
        cloud(d, cx - 2 + drift(4500, 1.2f), cy + 2);
        return;
    }
    if (code <= 48) {   // fog: dashed bands sliding past each other
        for (int r = 0; r < 4; r++) {
            int y = cy - 6 + r * 4, sh = drift(3000 + r * 700, 2.0f) * (r & 1 ? -1 : 1);
            for (int x = -8; x <= 8; x += 6) d.drawFastHLine(cx + x + sh + (r & 1) * 3, y, 4, SSD1306_WHITE);
        }
        return;
    }
    bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    bool storm = code >= 95;
    for (int i = 0; i < 3; i++) {   // falling drops or flakes, each on its own phase
        unsigned long per = snow ? 1800 : 650;
        float p = ((t + i * per / 3 + i * 97) % per) / (float)per;
        int x = cx - 5 + i * 5, y = cy + 3 + (int)(p * 5);
        if (snow) { x += drift(1400 + i * 300, 1.5f); d.drawPixel(x, y, SSD1306_WHITE); d.drawPixel(x - 1, y, SSD1306_WHITE);
                    d.drawPixel(x + 1, y, SSD1306_WHITE); d.drawPixel(x, y - 1, SSD1306_WHITE); d.drawPixel(x, y + 1, SSD1306_WHITE); }
        else d.drawLine(x, y, x - 1, y + 2, SSD1306_WHITE);
    }
    cloud(d, cx + drift(5000, 1.0f), cy - 3);
    if (storm) {   // a double flash every few seconds
        unsigned long f = t % 3200;
        if (f < 90 || (f > 200 && f < 260)) {
            d.drawLine(cx + 1, cy - 1, cx - 2, cy + 4, SSD1306_WHITE);
            d.drawLine(cx - 2, cy + 4, cx + 1, cy + 4, SSD1306_WHITE);
            d.drawLine(cx + 1, cy + 4, cx - 2, cy + 9, SSD1306_WHITE);
        }
    }
}

// --------------------------------------------------------------- render ---

void AppWeather::render() {
    if (!_dm) return;
    Adafruit_SSD1306& d = _dm->display();
    String name; float lat, lon;
    _cityInfo(_city, name, lat, lon);
    if (!name.length()) name = "WEATHER";
    name.toUpperCase();
    int pages = _cityCount() * 2, page = _city * 2 + _viewMode;
    if (page != _shownPage) { _shownPage = page; _pageAt = millis(); _dot.set(page); }

    if (!_data[_city].isValid) {
        UI::header(_dm, name.substring(0, 12).c_str(), nullptr, _enterAt);
        if (WiFi.status() != WL_CONNECTED) {
            weatherIcon(d, 3, 64, 30);
            _dm->drawCenteredText("WiFi disconnected", 46, 1);
        } else if (_fetchCity == _city || NetFetch::pending(FetchOwner::WEATHER)) {
            UI::loader(d, 64, 30);
            _dm->drawCenteredText("asking the sky", 44, 1);
        } else {
            _dm->drawCenteredText("No data", 26, 1);
            _dm->drawCenteredText("\xFB retry", 40, 1);
        }
        UI::pageDots(d, pages, _dot.get());
        return;
    }

    if (_viewMode == 0) _renderCurrent(name.substring(0, 12).c_str());
    else _renderForecast(name.substring(0, 12).c_str());
    UI::pageDots(d, pages, _dot.get());
}

void AppWeather::_renderCurrent(const char* name) {
    Adafruit_SSD1306& d = _dm->display();
    const WeatherData& w = _data[_city];
    unsigned long t0 = _pageAt;
    char buf[24];

    int y = 14 + UI::rise(t0, 0);
    weatherIcon(d, w.weatherCode, 11, y + 9);
    snprintf(buf, sizeof(buf), "%d", w.temp);
    _temp.set(buf);
    _temp.draw(d, 24, y + 1, 2, w.temp >= atoi(_temp.prev));
    d.setTextSize(2);
    d.setCursor(24 + _temp.width(2), y + 1);
    d.print((char)248);   // degree sign (code page 437)
    d.setTextSize(1);

    y = 14 + UI::rise(t0, 1);
    snprintf(buf, sizeof(buf), "feels %d%c", w.feels, (char)248);
    UI::textRight(d, SCREEN_W, y, buf);
    snprintf(buf, sizeof(buf), "hum %d%%", w.hum);
    UI::textRight(d, SCREEN_W, y + 10, buf);

    y = 35 + UI::rise(t0, 2);
    d.setCursor(0, y);
    d.print(_conditionName(w.weatherCode));
    snprintf(buf, sizeof(buf), "%dkm/h", w.wind);
    UI::textRight(d, SCREEN_W, y, buf);

    if (w.aqi >= 0) {   // India AQI; inverted pill when Poor or worse, its edge breathing slowly
        y = 46 + UI::rise(t0, 3);
        // "~" = estimated: Open-Meteo's modelled air quality, not a CPCB station reading
        snprintf(buf, sizeof(buf), "AQI ~%d %s", w.aqi, w.aqiCat);
        bool bad = w.aqi > 200;
        int tw = _dm->iconTextWidth(buf), px = (SCREEN_W - tw) / 2;
        if (bad) {
            d.fillRoundRect(px - 5, y - 1, tw + 9, 11, 3, SSD1306_WHITE);
            if (sinf(millis() / 900.0f) > 0) d.drawRoundRect(px - 7, y - 2, tw + 13, 13, 4, SSD1306_WHITE);
        } else {
            // a little scale: where today sits on the 0-500 CPCB range
            d.drawFastHLine(4, y + 10, SCREEN_W - 8, SSD1306_WHITE);
            int mx = 4 + constrain(w.aqi, 0, 500) * (SCREEN_W - 8) / 500;
            d.fillTriangle(mx - 2, y + 12, mx + 2, y + 12, mx, y + 10, SSD1306_WHITE);
        }
        _dm->printIconText(px, y + 1, buf, bad ? SSD1306_BLACK : SSD1306_WHITE);
    }
    UI::header(_dm, name, _status("NOW"), _enterAt);
}

void AppWeather::_renderForecast(const char* name) {
    Adafruit_SSD1306& d = _dm->display();
    const WeatherData& w = _data[_city];
    for (int i = 0; i < 3; i++) {
        int cx = 21 + i * 43;   // column centre
        int y = UI::rise(_pageAt, i, 10);
        char buf[12];
        int tw = _dm->iconTextWidth(w.day[i]);
        if (i == 0) {   // today in a pill
            d.fillRoundRect(cx - tw / 2 - 3, 13 + y, tw + 5, 10, 3, SSD1306_WHITE);
            _dm->printIconText(cx - tw / 2, 14 + y, w.day[i], SSD1306_BLACK);
        } else {
            _dm->printIconText(cx - tw / 2, 14 + y, w.day[i]);
        }
        weatherIcon(d, w.dailyCode[i], cx, 33 + y);
        snprintf(buf, sizeof(buf), "%d/%d%c", w.minTemp[i], w.maxTemp[i], (char)248);
        d.setCursor(cx - _dm->iconTextWidth(buf) / 2, 44 + y);
        d.print(buf);
        if (w.rain[i] >= 20) {   // drop + chance of rain
            snprintf(buf, sizeof(buf), "%d%%", w.rain[i]);
            int x = cx - (_dm->iconTextWidth(buf) + 5) / 2;
            d.drawPixel(x + 1, 52 + y, SSD1306_WHITE);
            d.fillRect(x, 53 + y, 3, 3, SSD1306_WHITE);
            d.drawPixel(x, 55 + y, SSD1306_BLACK);
            d.drawPixel(x + 2, 55 + y, SSD1306_BLACK);
            d.setCursor(x + 5, 51 + y);
            d.print(buf);
        }
        if (i) for (int yy = 14; yy < 58; yy += 3) d.drawPixel(cx - 22, yy, SSD1306_WHITE);
    }
    UI::header(_dm, name, _status("3-DAY"), _enterAt);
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
        w.okAt = millis();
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

// ✓ refresh shows dots until the answer lands; data the Pi hasn't renewed for 2 refreshes says "old"
const char* AppWeather::_status(const char* normal) const {
    static const char* DOTS[] = {".", "..", "..."};
    if (_forceCity == _city) return DOTS[(millis() / 300) % 3];
    if (_data[_city].okAt && millis() - _data[_city].okAt > 2 * WEATHER_REFRESH_MS) return "old";
    return normal;
}
