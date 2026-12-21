// Self-check for the one-touch gesture model in src/touch_input.cpp
#include "touch_input.h"
#include <cassert>
#include <cstdio>
#include <vector>

unsigned long g_fakeMillis = 0;
int g_fakePin = 0;

// Hold the pad for `ms`, then release; returns every event seen (polled every 5 ms)
static std::vector<TouchEvent> press(TouchInput& t, unsigned ms) {
    std::vector<TouchEvent> ev;
    auto run = [&](unsigned d) { for (unsigned i = 0; i < d; i += 5) { g_fakeMillis += 5; TouchEvent e = t.update(); if (e != TouchEvent::NONE) ev.push_back(e); } };
    g_fakePin = 1; run(ms);
    g_fakePin = 0; run(200);
    return ev;
}

int main() {
    TouchInput t; t.begin();
    using E = TouchEvent;
    assert((press(t, 100)  == std::vector<E>{E::PRESS, E::TAP}));
    assert((press(t, 480)  == std::vector<E>{E::PRESS, E::TAP}));
    assert((press(t, 800)  == std::vector<E>{E::PRESS, E::LONG_PRESS}));
    assert((press(t, 2500) == std::vector<E>{E::PRESS, E::HOLD, E::BACK}));
    assert((press(t, 4500) == std::vector<E>{E::PRESS, E::HOLD}));   // past cancel: release does nothing
    // two quick taps are two TAPs (no double-tap gesture, no waiting)
    auto a = press(t, 60), b = press(t, 60);
    assert(a.size() == 2 && b.size() == 2 && a[1] == E::TAP && b[1] == E::TAP);
    puts("touch_test: all passed");
}
