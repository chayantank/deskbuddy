// Renders the Settings list as it opens, as the pill springs down the rows, a value
// changing and a reset row asking "Sure?":  settings_preview <outdir>
#include "app_settings.h"
#include <cstdio>
#include <string>

unsigned long g_fakeMillis = 1000000;
int g_fakePin = 0;
TwoWire Wire;
FakeESP ESP;
void (*g_onDisplay)(const uint8_t*) = nullptr;

// Only what the Settings app and the face call
static uint8_t s_b = 2, s_eye = 0, s_h = 75; static bool s_24 = false, s_flip = false, s_auto = true;
static uint32_t s_sleep = 120000;
uint8_t Storage::getBrightness() { return s_b; }        void Storage::setBrightness(uint8_t v) { s_b = v; }
bool Storage::getTimeFormat24() { return s_24; }         void Storage::setTimeFormat24(bool v) { s_24 = v; }
bool Storage::getDisplayFlip() { return s_flip; }        void Storage::setDisplayFlip(bool v) { s_flip = v; }
uint8_t Storage::getEyeStyle() { return s_eye; }         void Storage::setEyeStyle(uint8_t v) { s_eye = v; }
uint32_t Storage::getSleepTimeout() { return s_sleep; }  void Storage::setSleepTimeout(uint32_t v) { s_sleep = v; }
bool Storage::getAutoCycle() { return s_auto; }          void Storage::setAutoCycle(bool v) { s_auto = v; }
uint8_t Storage::getHappiness() { return s_h; }          void Storage::setHappiness(uint8_t v) { s_h = v; }
void Storage::setWifi(const String&, const String&) {}
void Storage::eraseAll() {}
String WifiManager::getIP() const { return String("192.168.1.42"); }
void WifiManager::disconnect() {}

static std::string g_out;
static int g_n = 0;
static void shot(DisplayManager& dm) {
    const uint8_t* buf = dm.display().getBuffer();
    char n[64]; snprintf(n, sizeof n, "%s/%03d.pbm", g_out.c_str(), g_n++);
    FILE* f = fopen(n, "wb"); fprintf(f, "P4\n128 64\n");
    for (int y = 0; y < 64; y++) for (int xb = 0; xb < 16; xb++) {
        uint8_t r = 0; for (int k = 0; k < 8; k++) { int x = xb * 8 + k; if ((buf[x + (y / 8) * 128] >> (y & 7)) & 1) r |= 0x80 >> k; }
        fputc(r, f);
    }
    fclose(f);
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    g_out = argv[1];
    DisplayManager dm; dm.begin();
    Storage st; WifiManager wifi;
    FaceRenderer face; face.begin(&dm, &st);
    AppSettings a; a.begin(&dm, &st, &wifi, &face); a.onEnter();
    auto frame = [&](int ms) { g_fakeMillis += ms; dm.beginFrame(); a.update(); a.render(); shot(dm); };
    frame(40); frame(120); frame(500);                                  // opening
    a.handleTouch(TouchEvent::TAP); frame(60); frame(120); frame(500);  // pill springs to row 2
    a.handleTouch(TouchEvent::LONG_PRESS); frame(60); frame(200); frame(500);   // 12h -> 24h
    for (int i = 0; i < 4; i++) a.handleTouch(TouchEvent::TAP);         // down to Pet Mood: the list scrolls
    frame(80); frame(160); frame(500);
    for (int i = 0; i < 3; i++) a.handleTouch(TouchEvent::TAP);         // Reset WiFi
    a.handleTouch(TouchEvent::LONG_PRESS); frame(60); frame(200); frame(1500);  // armed: Sure?
    a.handleTouch(TouchEvent::TAP); a.handleTouch(TouchEvent::TAP); frame(80); frame(200); frame(600);   // IP, last row
}
