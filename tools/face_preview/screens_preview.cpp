// Renders Weather, Server and Clock screens with real JSON from the Pi:
//   screens_preview <weather.json> <server.json> <outdir>
#include "app_weather.h"
#include "app_server.h"
#include "app_clock.h"
#include <WiFi.h>
#include <cstdio>
#include <fstream>
#include <sstream>

unsigned long g_fakeMillis = 1000000;
int g_fakePin = 0;
TwoWire Wire;
FakeWiFi WiFi;
std::string g_fakeBody;
void (*g_onDisplay)(const uint8_t*) = nullptr;

// The apps include the real storage.h; only the getters they call are defined here
String Storage::getCityName() { return String("New Delhi"); }
String Storage::getCities() { return String(""); }
uint8_t Storage::getPomoMin(int p) { static const uint8_t D[3] = {25, 5, 15}; return D[p]; }
float Storage::getLatitude() { return 28.61f; }
float Storage::getLongitude() { return 77.21f; }
static uint8_t s_clockMode = 0;
uint8_t Storage::getClockMode() { return s_clockMode; }
void Storage::setClockMode(uint8_t m) { s_clockMode = m; }
bool Storage::getTimeFormat24() { return false; }

// Fixed 9:47:30 PM, Tue 22 Dec, for the clock faces
int TimeService::getHour() const { return 21; }
int TimeService::getMinute() const { return 47; }
int TimeService::getSecond() const { return 30; }
String TimeService::getFormattedDate() const { return String("TUE, DEC 22"); }

static std::string slurp(const char* p) { std::ifstream in(p); std::stringstream ss; ss << in.rdbuf(); return ss.str(); }
static std::string g_out;
static int g_n = 0;
static void shot(DisplayManager& dm) {
    const uint8_t* buf = dm.display().getBuffer();
    char n[64]; snprintf(n, sizeof n, "%s/%02d.pbm", g_out.c_str(), g_n++);
    FILE* f = fopen(n, "wb"); fprintf(f, "P4\n128 64\n");
    for (int y = 0; y < 64; y++) for (int xb = 0; xb < 16; xb++) {
        uint8_t r = 0; for (int k = 0; k < 8; k++) { int x = xb * 8 + k; if ((buf[x + (y / 8) * 128] >> (y & 7)) & 1) r |= 0x80 >> k; }
        fputc(r, f);
    }
    fclose(f);
}

int main(int argc, char** argv) {
    if (argc != 4) return 2;
    g_out = argv[3];
    DisplayManager dm; dm.begin();
    Storage st;
    g_fakeBody = slurp(argv[1]);
    AppWeather w; w.begin(&dm, &st, nullptr); w.onEnter();
    for (int i = 0; i < 4; i++) w.backgroundUpdate();   // collect each city's answer
    for (int v = 0; v < 2; v++) { dm.beginFrame(); w.render(); shot(dm); w.handleTouch(TouchEvent::TAP); }
    g_fakeBody = slurp(argv[2]);
    AppServer s; s.begin(&dm, &st); s.onEnter(); s.update();
    for (int v = 0; v < 2; v++) { dm.beginFrame(); s.render(); shot(dm); s.handleTouch(TouchEvent::TAP); }
    TimeService ts;
    AppClock c; c.begin(&dm, &ts, &st); c.onEnter();
    for (int m = 0; m < 6; m++) {
        if (m == 3) c.handleTouch(TouchEvent::LONG_PRESS);                       // stopwatch running
        g_fakeMillis += 5000;   // let the mode-name flash fade
        c.tick(); dm.beginFrame(); c.render(); shot(dm);
        c.handleTouch(TouchEvent::TAP);
    }
    s_clockMode = (uint8_t)ClockMode::MODE_POMODORO; c.onEnter();   // Pomodoro, 7 min into focus 1
    c.handleTouch(TouchEvent::LONG_PRESS); g_fakeMillis += 7 * 60000 + 12000;
    c.tick(); dm.beginFrame(); c.render(); shot(dm);
}
