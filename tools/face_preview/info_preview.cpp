// Renders every page of the India Info app from a saved feed JSON: info_preview <feed.json> <outdir>
#include "app_world_info.h"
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

static void writePBM(const std::string& path, const uint8_t* buf) {
    FILE* f = fopen(path.c_str(), "wb");
    fprintf(f, "P4\n128 64\n");
    for (int y = 0; y < 64; y++)
        for (int xb = 0; xb < 16; xb++) {
            uint8_t row = 0;
            for (int i = 0; i < 8; i++) { int x = xb * 8 + i; if ((buf[x + (y / 8) * 128] >> (y & 7)) & 1) row |= 0x80 >> i; }
            fputc(row, f);
        }
    fclose(f);
}

int main(int argc, char** argv) {
    if (argc != 3) { fprintf(stderr, "usage: info_preview feed.json outdir\n"); return 2; }
    std::ifstream in(argv[1]); std::stringstream ss; ss << in.rdbuf(); g_fakeBody = ss.str();
    DisplayManager dm; dm.begin();
    Storage st;
    AppWorldInfo app; app.begin(&dm, &st); app.onEnter();
    // One row per page: as it opens, then settled; news also gliding to its next lines
    for (int p = 0; p < (int)InfoType::COUNT; p++) {
        unsigned long base = g_fakeMillis;
        int at[4] = {60, 160, 2600, 5200};
        for (int f = 0; f < 4; f++) {
            g_fakeMillis = base + at[f];
            if (f == 3 && p >= 3 && p <= 7) g_fakeMillis = base + 4600 + 120;   // mid-glide
            dm.beginFrame(); app.update(); app.render();
            char n[32]; snprintf(n, sizeof n, "/%02d%d.pbm", p, f);
            writePBM(std::string(argv[2]) + n, dm.display().getBuffer());
        }
        app.handleTouch(TouchEvent::TAP);
    }
}
