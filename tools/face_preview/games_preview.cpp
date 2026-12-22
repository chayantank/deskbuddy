// Drives the games list and each game with scripted touches and dumps labelled frames:
//   games_preview <outdir>      -> <outdir>/<game>/NN_label.pbm
#define private public   // the autopilots peek at obstacle positions
#include "app_games.h"
#include "game_dino.h"
#include "game_flappy.h"
#include "game_stack.h"
#include "game_reaction.h"
#undef private
#include <cstdio>
#include <string>
#include <functional>
#include <sys/stat.h>

static const int DINO_X = 16;
unsigned long g_fakeMillis = 1000000;
int g_fakePin = 0;
TwoWire Wire;
void (*g_onDisplay)(const uint8_t*) = nullptr;

// Only the Storage getters the games call
static int32_t s_hi[4] = {0, 0, 0, 9999};
int32_t Storage::getDinoHighScore() { return s_hi[0]; }
void Storage::setDinoHighScore(int32_t v) { s_hi[0] = v; }
int32_t Storage::getFlappyHighScore() { return s_hi[1]; }
void Storage::setFlappyHighScore(int32_t v) { s_hi[1] = v; }
int32_t Storage::getStackHighScore() { return s_hi[2]; }
void Storage::setStackHighScore(int32_t v) { s_hi[2] = v; }
int32_t Storage::getReactionBest() { return s_hi[3]; }
void Storage::setReactionBest(int32_t v) { s_hi[3] = v; }

static DisplayManager dm;
static std::string g_dir;
static int g_n = 0;

static void shot(const char* label) {
    const uint8_t* buf = dm.display().getBuffer();
    char n[256]; snprintf(n, sizeof n, "%s/%02d_%s.pbm", g_dir.c_str(), g_n++, label);
    FILE* f = fopen(n, "wb"); fprintf(f, "P4\n128 64\n");
    for (int y = 0; y < 64; y++) for (int xb = 0; xb < 16; xb++) {
        uint8_t r = 0; for (int k = 0; k < 8; k++) { int x = xb * 8 + k; if ((buf[x + (y / 8) * 128] >> (y & 7)) & 1) r |= 0x80 >> k; }
        fputc(r, f);
    }
    fclose(f);
}
static void dir(const char* out, const char* name) { g_dir = std::string(out) + "/" + name; mkdir(g_dir.c_str(), 0755); g_n = 0; }

template <class G> static void frame(G& g, std::function<void()> pilot = nullptr) {
    g_fakeMillis += FRAME_TIME_MS;
    if (pilot) pilot();
    g.update();
    dm.beginFrame();
    g.render();
}
template <class G> static void run(G& g, int ms, std::function<void()> pilot = nullptr) {
    for (int t = 0; t < ms; t += FRAME_TIME_MS) frame(g, pilot);
}
// Run until cond() is true (or timeout), then shoot
template <class G> static bool until(G& g, std::function<bool()> cond, int maxMs, std::function<void()> pilot = nullptr) {
    for (int t = 0; t < maxMs; t += FRAME_TIME_MS) { frame(g, pilot); if (cond()) return true; }
    return false;
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const char* out = argv[1];
    srand(7);
    dm.begin();
    Storage st;

    // ---- Games list ----
    {
        dir(out, "list");
        s_hi[0] = 238; s_hi[1] = 0; s_hi[2] = 12; s_hi[3] = 231;
        AppGames a; a.begin(&dm, &st, nullptr); a.onEnter();
        run(a, 66); shot("enter_swing");
        run(a, 600); shot("dino");
        run(a, 500); shot("dino_hop");
        a.handleTouch(TouchEvent::TAP); run(a, 100); shot("tap_slide");
        run(a, 100); shot("tap_overshoot");
        run(a, 600); shot("flappy");
        a.handleTouch(TouchEvent::TAP); run(a, 800); shot("stack");
        a.handleTouch(TouchEvent::TAP); run(a, 800); shot("reaction_wait");
        run(a, 1200); shot("reaction_flash");
        a.handleTouch(TouchEvent::TAP); run(a, 800);
        a.handleTouch(TouchEvent::LONG_PRESS); run(a, 100); shot("launch");
        run(a, 300); shot("game_ready");
    }

    // ---- Dino ----
    {
        dir(out, "dino");
        s_hi[0] = 140;
        GameDino g(&dm, &st, nullptr); g.onEnter();
        run(g, 120); shot("ready_in");
        run(g, 600); shot("ready");
        g.handleTouch(TouchEvent::TAP);
        auto pilot = [&]() {
            for (auto& o : g._obs) if (o.active && !o.passed && o.type != 3 && o.x - DINO_X < 22 + g._speed * 3 && o.x > DINO_X) g.handleTouch(TouchEvent::TAP);
        };
        run(g, 200, pilot); shot("start_hop");
        until(g, [&] { for (auto& o : g._obs) if (o.active && o.x - DINO_X < 40 && o.x > DINO_X + 20) return true; return false; }, 6000);
        shot("worried");
        until(g, [&] { return g._isJumping && g._dinoVY > -1; }, 3000, pilot); shot("jump_peak");
        until(g, [&] { return g._score >= 100; }, 20000, pilot); run(g, 100, pilot); shot("milestone_pop");
        until(g, [&] { for (auto& o : g._obs) if (o.active && o.type >= 2) return o.x < 90; return false; }, 30000, pilot); shot("bird");
        until(g, [&] { return g._state == 2; }, 20000);   // pilot off: crash
        shot("crash");
        run(g, 100); shot("crash_shake");
        run(g, 400); shot("over_slide");
        run(g, 400); shot("over_count");
        run(g, 1000); shot("over_newbest");
        g.handleTouch(TouchEvent::TAP);
        run(g, 100); g._dist = 600; run(g, 100);
        until(g, [&] { return g._state == 2; }, 20000);
        run(g, 2000); shot("over_plain");
    }
    // ---- Flappy ----
    {
        dir(out, "flappy");
        s_hi[1] = 3;
        GameFlappy g(&dm, &st, nullptr); g.onEnter();
        run(g, 120); shot("ready_in");
        run(g, 700); shot("ready");
        g.handleTouch(TouchEvent::TAP);
        auto pilot = [&]() {
            const GameFlappy::Pipe* p = nullptr;
            for (auto& q : g._pipes) if (q.x + 12 > 22 && (!p || q.x < p->x)) p = &q;
            if (g._birdY > p->gapY + p->gapH - 7 && g._birdVel > 0) g.handleTouch(TouchEvent::TAP);
        };
        run(g, 150, pilot); shot("flap");
        until(g, [&] { return g._score >= 1; }, 8000, pilot); run(g, 130, pilot); shot("score_pop");
        until(g, [&] { for (auto& q : g._pipes) if (q.x < 34 && q.x > 18) return true; return false; }, 8000, pilot); shot("in_pipe");
        until(g, [&] { return g._score >= 6; }, 30000, pilot); shot("later");
        until(g, [&] { return g._state == GameFlappy::State::GAME_OVER; }, 20000); shot("crash");
        run(g, 120); shot("tumble");
        run(g, 500); shot("over_slide");
        run(g, 1400); shot("over_newbest");
        g.handleTouch(TouchEvent::TAP); run(g, 100);
        until(g, [&] { return g._state == GameFlappy::State::GAME_OVER; }, 20000);
        run(g, 2200); shot("over_plain");
    }
    // ---- Stack ----
    {
        dir(out, "stack");
        s_hi[2] = 4;
        GameStack g(&dm, &st, nullptr); g.onEnter();
        run(g, 120); shot("ready_in");
        run(g, 700); shot("ready");
        g.handleTouch(TouchEvent::TAP);
        auto placeAt = [&](float off) {   // wait until the block is `off` px from the top block, then drop it
            const auto& t = g._stack[g._stackHeight - 1];
            until(g, [&] { return fabsf(g._currX - (t.x + off)) < 1.0f; }, 8000);
            g.handleTouch(TouchEvent::TAP);
        };
        run(g, 300); shot("sliding");
        placeAt(6); run(g, 66); shot("trim_debris");
        placeAt(0); run(g, 33); shot("perfect");
        placeAt(0); placeAt(0); run(g, 100); shot("combo_grow");
        for (int i = 0; i < 6; i++) placeAt(i & 1 ? -3 : 2);
        run(g, 400); shot("tall_camera");
        until(g, [&] { const auto& t = g._stack[g._stackHeight - 1]; return g._currX > t.x + t.w + 4; }, 8000);
        g.handleTouch(TouchEvent::TAP); run(g, 100); shot("miss_fall");
        run(g, 500); shot("over_slide");
        run(g, 1400); shot("over_newbest");
        g.handleTouch(TouchEvent::TAP); run(g, 300);
        placeAt(10); run(g, 300);
        until(g, [&] { const auto& t = g._stack[g._stackHeight - 1]; return g._currX > t.x + t.w + 4; }, 8000);
        g.handleTouch(TouchEvent::TAP); run(g, 2500); shot("over_plain");
    }
    // ---- Reaction ----
    {
        dir(out, "reaction");
        s_hi[3] = 300;
        GameReaction g(&dm, &st, nullptr); g.onEnter();
        run(g, 120); shot("ready_in");
        run(g, 700); shot("ready");
        g.handleTouch(TouchEvent::TAP);
        run(g, 700); shot("wait");
        until(g, [&] { return g._state == 2; }, 6000); shot("go");
        run(g, 100); shot("go_burst");
        run(g, 110); g.handleTouch(TouchEvent::TAP);
        run(g, 400); shot("result_count");
        run(g, 1500); shot("result_newbest");
        g.handleTouch(TouchEvent::TAP); run(g, 300);
        g.handleTouch(TouchEvent::TAP); run(g, 60); shot("too_soon");
        run(g, 1200); shot("too_soon_hint");
        g.handleTouch(TouchEvent::TAP);
        until(g, [&] { return g._state == 2; }, 6000); run(g, 420); g.handleTouch(TouchEvent::TAP);
        run(g, 2000); shot("result_plain");
    }
    return 0;
}
