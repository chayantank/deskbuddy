// Renders the menu, boot logo, hold icons and transitions with the real firmware code:
//   menu_preview <outdir>   -> <outdir>/{boot,menu,hold,trans}/NNN_<label>.pbm and <outdir>/anim/NNNN.pbm
#include "menu_system.h"
#include "config.h"
#include <cstdio>
#include <string>
#include <vector>
#include <sys/stat.h>

unsigned long g_fakeMillis = 1000;
int g_fakePin = 0;
TwoWire Wire;
void (*g_onDisplay)(const uint8_t*) = nullptr;

static std::string g_dir;
static int g_n = 0, g_anim = 0;
static const uint8_t* g_last = nullptr;

static void writePBM(const std::string& path, const uint8_t* buf) {
    FILE* f = fopen(path.c_str(), "wb");
    fprintf(f, "P4\n128 64\n");
    for (int y = 0; y < 64; y++)
        for (int xb = 0; xb < 16; xb++) {
            uint8_t r = 0;
            for (int k = 0; k < 8; k++) { int x = xb * 8 + k; if ((buf[x + (y / 8) * 128] >> (y & 7)) & 1) r |= 0x80 >> k; }
            fputc(r, f);
        }
    fclose(f);
}

static void still(const char* sub, const char* label) {
    char n[256]; snprintf(n, sizeof n, "%s/%s/%03d_%s.pbm", g_dir.c_str(), sub, g_n++, label);
    writePBM(n, g_last);
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    g_dir = argv[1];
    for (const char* s : {"boot", "menu", "hold", "trans", "anim"}) mkdir((g_dir + "/" + s).c_str(), 0755);
    g_onDisplay = [](const uint8_t* b) {
        g_last = b;
        char n[64]; snprintf(n, sizeof n, "/anim/%04d.pbm", g_anim++);
        writePBM(g_dir + n, b);
    };
    DisplayManager dm; dm.begin();
    MenuSystem menu; menu.begin(&dm);
    Adafruit_SSD1306& d = dm.display();

    // Boot logo
    unsigned long t0 = g_fakeMillis;
    std::vector<int> bootShots = {60, 140, 220, 320, 520, 700, 830, 1000, 1180, 1300, 1520, 1650};
    size_t bi = 0;
    for (unsigned long t = 0; t <= DisplayManager::BOOT_LOGO_MS; t += FRAME_TIME_MS) {
        g_fakeMillis = t0 + t;
        dm.clear(); dm.drawBootLogo(t); dm.show();
        if (bi < bootShots.size() && (int)t >= bootShots[bi]) { char l[16]; snprintf(l, sizeof l, "%lums", t); still("boot", l); bi++; }
    }

    // A stand-in app screen to transition from/to
    auto fakeApp = [&](const char* name) {
        d.drawRoundRect(0, 0, 128, 64, 3, 1);
        dm.drawCenteredText(name, 20, 2);
        dm.drawCenteredText("app screen", 44, 1);
    };
    auto frame = [&](bool menuOn, const char* app) {
        g_fakeMillis += FRAME_TIME_MS;
        dm.beginFrame();
        if (menuOn) { menu.update(); if (menu.isActive()) menu.render(); }
        else fakeApp(app);
        dm.show();
    };
    for (int i = 0; i < 10; i++) frame(false, "FACE");

    // Menu entrance (slides up over the face)
    g_n = 0;
    menu.show(AppID::FACE);
    for (int i = 0; i < 14; i++) { frame(true, ""); if (i % 2 == 0) { char l[16]; snprintf(l, sizeof l, "enter%dms", (i + 1) * 33); still("menu", l); } }
    for (int i = 0; i < 40; i++) frame(true, "");
    still("menu", "rest");
    // Tap through every item, capturing the spring mid-way
    for (int it = 0; it < 7; it++) {
        menu.handleTouch(TouchEvent::TAP);
        for (int i = 0; i < 30; i++) {
            frame(true, "");
            if (it < 2 && (i == 2 || i == 5 || i == 8 || i == 12)) { char l[16]; snprintf(l, sizeof l, "slide%d", i); still("menu", l); }
        }
        still("menu", "item");
    }
    // Idle life on one item (live icon parts, glances, twinkles)
    for (int i = 0; i < 150; i++) { frame(true, ""); if (i % 30 == 0) still("menu", "idle"); }
    // Every item's live animation over time
    for (int it = 0; it < 7; it++) {
        menu.handleTouch(TouchEvent::TAP);
        for (int i = 0; i < 70; i++) { frame(true, ""); if (i == 40 || i == 60) still("menu", "live"); }
    }
    // Open: zoom, then the app irises in (like switchApp)
    g_n = 0;
    menu.handleTouch(TouchEvent::LONG_PRESS);
    for (int i = 0; i < 12 && menu.getSelectedApp() == AppID::NONE; i++) { frame(true, ""); still("trans", "open"); }
    for (int i = 0; i < 3 && menu.getSelectedApp() == AppID::NONE; i++) frame(true, "");
    menu.hide(); menu.clearSelectedApp();
    dm.startTransition(Transition::FADE, 300);
    for (int i = 0; i < 10; i++) { frame(false, "CLOCK"); still("trans", "iris"); }
    // Back to the menu from an app (slide up), then menu to app via a slide
    menu.show(AppID::CLOCK);
    for (int i = 0; i < 8; i++) { frame(true, ""); if (i % 2) still("trans", "slideup"); }
    for (int i = 0; i < 20; i++) frame(true, "");
    menu.hide();
    dm.startTransition(Transition::SLIDE_LEFT, 300);
    for (int i = 0; i < 9; i++) { frame(false, "INFO"); if (i % 2) still("trans", "slideleft"); }

    // Hold icon phases (drawn over an app screen like drawHoldRing does)
    g_n = 0;
    struct H { HoldIcon ic; float p; int after; const char* l; } hs[] = {
        {HoldIcon::RING, 0.15f, 0, "ring15"}, {HoldIcon::RING, 0.5f, 0, "ring50"}, {HoldIcon::RING, 0.85f, 0, "ring85"},
        {HoldIcon::CHECK, 0, 1, "check_pop"}, {HoldIcon::CHECK, 0, 3, "check_pop2"}, {HoldIcon::CHECK, 0, 12, "check"},
        {HoldIcon::BACK, 0, 2, "back_pop"}, {HoldIcon::BACK, 0, 12, "back"}, {HoldIcon::HEART, 0, 12, "heart"},
        {HoldIcon::HEART, 0, 27, "heart_beat"}, {HoldIcon::CANCEL, 0, 2, "cancel_pop"}, {HoldIcon::CANCEL, 0, 12, "cancel"}};
    for (auto& h : hs) {
        for (int i = 0; i <= h.after; i++) {
            g_fakeMillis += FRAME_TIME_MS;
            dm.beginFrame(); fakeApp("HOLD"); dm.drawHoldIcon(h.ic, h.p); dm.show();
        }
        still("hold", h.l);
    }
    return 0;
}
