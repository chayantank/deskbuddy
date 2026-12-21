// Native face preview: runs the real FaceRenderer on the Mac and dumps 128x64 frames as PBM.
//   preview sheet <dir>   one still per expression (<dir>/NN_Name.pbm)
//   preview anim  <dir>   every expression for 2 s at 30 fps (<dir>/NNNN.pbm)
//   optional 3rd arg: eye style 0-3
#include "face_renderer.h"
#include "storage.h"
#include <cstdio>
#include <string>

unsigned long g_fakeMillis = 0;
int g_fakePin = 0;
TwoWire Wire;
void (*g_onDisplay)(const uint8_t*) = nullptr;

static void writePBM(const std::string& path, const uint8_t* buf) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { perror(path.c_str()); exit(1); }
    fprintf(f, "P4\n128 64\n");
    for (int y = 0; y < 64; y++)
        for (int xb = 0; xb < 16; xb++) {
            uint8_t row = 0;
            for (int i = 0; i < 8; i++) {
                int x = xb * 8 + i;
                if ((buf[x + (y / 8) * 128] >> (y & 7)) & 1) row |= 0x80 >> i;
            }
            fputc(row, f);
        }
    fclose(f);
}

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: preview sheet|anim <dir> [eye style 0-3]\n"); return 2; }
    std::string mode = argv[1], dir = argv[2];
    srand(1);
    DisplayManager dm; dm.begin();
    Storage st;
    FaceRenderer face; face.begin(&dm, &st);
    if (argc > 3) face.setEyeStyle((EyeStyle)atoi(argv[3]));
    const int N = (int)Expression::COUNT;
    int frame = 0;
    auto step = [&](bool dump) {
        g_fakeMillis += FRAME_TIME_MS;
        dm.beginFrame();
        face.update();
        face.render();
        if (dump) { char n[32]; snprintf(n, sizeof n, "/%04d.pbm", frame++); writePBM(dir + n, dm.display().getBuffer()); }
    };
    if (mode == "pet") {   // scripted taps; prints the expression after each step
        auto run = [&](int ms) { for (int i = 0; i < ms / FRAME_TIME_MS; i++) step(false); };
        auto show = [&](const char* what) { printf("%-28s -> %s\n", what, face.getExpressionName(face.getExpression())); };
        run(1000); show("start");
        face.onTouch(); run(300); show("1 tap");
        run(2500); show("2.5 s later");
        for (int i = 0; i < 4; i++) { face.onTouch(); run(200); } show("4 quick taps");
        run(3000); show("3 s later");
        for (int i = 0; i < 10; i++) { face.onTouch(); run(150); } show("10 quick taps (poked)");
        run(1600); show("1.6 s later");
        run(2200); show("2.2 s more");
        run(SLEEP_TIMEOUT_MS + 1000); show("idle past sleep timeout");
        face.onTouch(); run(300); show("tap while asleep");
        run(900); show("0.9 s later");
        run(2000); show("2 s more");
        return 0;
    }
    for (int e = 0; e < N; e++) {
        face.resetIdleTimer();
        face.setExpression((Expression)e);
        if (mode == "sheet") {
            for (int i = 0; i < 45; i++) step(false);   // settle 1.5 s (toast banner gone)
            // keep the fullest of the next 30 frames, so a blink never ends up in the still
            static uint8_t best[1024]; int bestLit = -1;
            for (int i = 0; i < 30; i++) {
                step(false);
                const uint8_t* b = dm.display().getBuffer(); int lit = 0;
                for (int k = 0; k < 1024; k++) lit += __builtin_popcount(b[k]);
                if (lit > bestLit) { bestLit = lit; memcpy(best, b, 1024); }
            }
            memcpy(dm.display().getBuffer(), best, 1024);
            char n[64]; snprintf(n, sizeof n, "/%02d_%s.pbm", e, face.getExpressionName((Expression)e));
            writePBM(dir + n, dm.display().getBuffer());
        } else {
            for (int i = 0; i < 60; i++) step(true);
        }
    }
    return 0;
}
