// Renders Weather, Server and Clock screens with real JSON from the Pi, several frames per
// screen at different moments so the animations can be checked:
//   screens_preview <weather.json> <server.json> <outdir>
// Each row of the sheet is one screen; frames run left to right (times in ms after it opened).
#include "app_weather.h"
#include "app_server.h"
#include "app_clock.h"
#include <WiFi.h>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <initializer_list>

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

// Time runs with the fake clock: 9:47:30 PM at the start, Tue 22 Dec
static long secs() { return 21 * 3600 + 47 * 60 + 30 + (long)(g_fakeMillis - 1000000) / 1000; }
int TimeService::getHour() const { return secs() / 3600 % 24; }
int TimeService::getMinute() const { return secs() / 60 % 60; }
int TimeService::getSecond() const { return secs() % 60; }
String TimeService::getFormattedDate() const { return String("TUE, DEC 22"); }

static std::string slurp(const char* p) { std::ifstream in(p); std::stringstream ss; ss << in.rdbuf(); return ss.str(); }
static std::string g_out;
static int g_n = 0;
static const char* g_tag = "w";   // sheet: w = weather, s = server, c = clock
static void shot(DisplayManager& dm) {
    const uint8_t* buf = dm.display().getBuffer();
    char n[64]; snprintf(n, sizeof n, "%s/%s%03d.pbm", g_out.c_str(), g_tag, g_n++);
    FILE* f = fopen(n, "wb"); fprintf(f, "P4\n128 64\n");
    for (int y = 0; y < 64; y++) for (int xb = 0; xb < 16; xb++) {
        uint8_t r = 0; for (int k = 0; k < 8; k++) { int x = xb * 8 + k; if ((buf[x + (y / 8) * 128] >> (y & 7)) & 1) r |= 0x80 >> k; }
        fputc(r, f);
    }
    fclose(f);
}
// One sheet row: the same screen at 4 moments, measured from now; the clock ends at the last one
template <class F> static void row(DisplayManager& dm, F draw, std::initializer_list<int> at) {
    unsigned long base = g_fakeMillis;
    for (int ms : at) { g_fakeMillis = base + ms; dm.beginFrame(); draw(); shot(dm); }
}
static std::string withCodes(std::string body, int now, int d0, int d1, int d2) {
    // swap the weather codes and give the days some rain, to see every icon
    char b[512];
    snprintf(b, sizeof b, "{\"t\":31,\"feels\":35,\"hum\":62,\"code\":%d,\"wind\":14,\"days\":[{\"day\":\"Today\",\"lo\":24,\"hi\":33,\"code\":%d,\"rain\":70},"
             "{\"day\":\"Wed\",\"lo\":23,\"hi\":31,\"code\":%d,\"rain\":20},{\"day\":\"Thu\",\"lo\":22,\"hi\":30,\"code\":%d,\"rain\":0}],\"aqi\":88,\"aqi_cat\":\"Satisfactory\"}",
             now, d0, d1, d2);
    return b;
}

int main(int argc, char** argv) {
    if (argc != 4) return 2;
    g_out = argv[3];
    DisplayManager dm; dm.begin();
    Storage st;
    std::initializer_list<int> ENTER = {60, 150, 400, 1400};

    // Weather: loading, then city now / forecast as they open, then other skies
    AppWeather w; w.begin(&dm, &st, nullptr); w.onEnter();
    row(dm, [&] { w.render(); }, {0, 300, 600, 900});
    g_fakeBody = slurp(argv[1]);
    for (int i = 0; i < 4; i++) w.backgroundUpdate();   // collect each city's answer
    w.onEnter();
    row(dm, [&] { w.render(); }, ENTER);
    w.handleTouch(TouchEvent::TAP);
    row(dm, [&] { w.render(); }, ENTER);
    int skies[3][4] = {{2, 0, 2, 3}, {61, 45, 61, 71}, {95, 95, 80, 1}};
    for (auto& k : skies) {
        g_fakeBody = withCodes(g_fakeBody, k[0], k[1], k[2], k[3]);
        w.reloadCities(); for (int i = 0; i < 4; i++) w.backgroundUpdate();
        w.onEnter();
        row(dm, [&] { w.render(); }, {500, 1300, 2100});
        w.handleTouch(TouchEvent::TAP);
        dm.beginFrame(); w.render();   // the page change registers on its first frame
        g_fakeMillis += 700; dm.beginFrame(); w.render(); shot(dm);
    }

    // Server: live page (a fresh sample lands at +3 s), storage page
    g_tag = "s";
    g_fakeBody = slurp(argv[2]);
    AppServer s; s.begin(&dm, &st); s.onEnter();
    row(dm, [&] { s.update(); s.render(); }, {0, 150, 400, 3500});
    s.handleTouch(TouchEvent::TAP);
    row(dm, [&] { s.update(); s.render(); }, ENTER);

    // Clock: every mode as it opens, with the mode name popping in
    g_tag = "c";
    TimeService ts;
    AppClock c; c.begin(&dm, &ts, &st); c.onEnter();
    g_fakeMillis = 1000000 + 29000;   // 9:47:59, so the minute rolls over in this row
    row(dm, [&] { c.tick(); c.render(); }, {0, 1050, 1150, 1500});
    for (int m = 1; m < 6; m++) {
        c.handleTouch(TouchEvent::TAP);
        if (m == 3) c.handleTouch(TouchEvent::LONG_PRESS);   // stopwatch running
        row(dm, [&] { c.tick(); c.render(); }, {80, 300, 1200, 4300});
    }
    // Timer: pick 5 min (the chip slides), start it, 61 s later
    s_clockMode = (uint8_t)ClockMode::MODE_TIMER; c.onEnter();
    c.handleTouch(TouchEvent::TAP);
    row(dm, [&] { c.tick(); c.render(); }, {60, 160, 400});
    c.handleTouch(TouchEvent::LONG_PRESS);
    g_fakeMillis += 61000;
    c.tick(); dm.beginFrame(); c.render(); shot(dm);
    // Pomodoro: 7 min into focus 1, then the end of a focus session
    s_clockMode = (uint8_t)ClockMode::MODE_POMODORO; c.onEnter();
    c.handleTouch(TouchEvent::LONG_PRESS); g_fakeMillis += 7 * 60000 + 12000;
    row(dm, [&] { c.tick(); c.render(); }, {0, 900, 1900});
    g_fakeMillis += 18 * 60000;
    row(dm, [&] { c.tick(); c.render(); }, {0, 200, 500, 1200});
    c.takeTimerDone();
}
