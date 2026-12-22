#!/usr/bin/env python3
# Menu icon pixel art (24x24, 1-bit). Prints the C arrays for include/icons.h:
#   python3 tools/icon_art.py            -> C source on stdout
#   python3 tools/icon_art.py sheet out  -> out.pbm preview of all icons (normal + inverted)
# Moving parts (clock hands, sun rays, LEDs, blink...) are drawn live in menu_system.cpp.
import math, sys

N = 24

def blank(): return [[0] * N for _ in range(N)]

def put(g, x, y, v=1):
    if 0 <= x < N and 0 <= y < N: g[y][x] = v

def ring(g, cx, cy, ro, ri, v=1):
    for y in range(N):
        for x in range(N):
            d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if ri <= d < ro: g[y][x] = v

def disc(g, cx, cy, r, v=1): ring(g, cx, cy, r, -1, v)

def rect(g, x0, y0, x1, y1, v=1):   # inclusive
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1): put(g, x, y, v)

def rrect(g, x0, y0, x1, y1, r, v=1):   # filled, corner radius r (pixel-perfect like GFX)
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            dx = max(x0 + r - x, 0, x - (x1 - r)); dy = max(y0 + r - y, 0, y - (y1 - r))
            if dx * dx + dy * dy <= r * r + r * 0.8: put(g, x, y, v)

def frame(g, x0, y0, x1, y1, r, t=2):    # rounded outline, t px thick
    rrect(g, x0, y0, x1, y1, r); rrect(g, x0 + t, y0 + t, x1 - t, y1 - t, max(r - t, 0), 0)

# ---- the icons ----
def face():   # the pet itself: rounded head, small smile (its eyes are live)
    g = blank()
    frame(g, 1, 3, 22, 21, 5)
    rect(g, 1, 3, 1, 3, 0)
    for x in range(10, 14): put(g, x, 17)
    put(g, 9, 16); put(g, 14, 16)
    rect(g, 10, 0, 13, 0); rect(g, 11, 1, 12, 2)   # antenna
    return g

def clock():  # dial with 4 ticks; hands are live
    g = blank()
    ring(g, 12, 12, 11.4, 9.4)
    for (x, y) in [(11, 4), (12, 4), (11, 19), (12, 19), (4, 11), (4, 12), (19, 11), (19, 12)]: put(g, x, y)
    rect(g, 11, 11, 12, 12)
    return g

def art(rows): return [[1 if c == '#' else 0 for c in r.ljust(N, '.')] for r in rows + [''] * (N - len(rows))]

def weather():  # sun behind a cloud; rays are live
    cloud = blank()
    disc(cloud, 7.5, 17, 3.8); disc(cloud, 14.5, 14, 5.6); disc(cloud, 19.5, 17.5, 3.4)
    rrect(cloud, 3, 17, 22, 21, 2)
    g = blank()
    disc(g, 8.5, 8.5, 4.8)
    inside = lambda x, y: 0 <= x < N and 0 <= y < N and cloud[y][x]
    for y in range(N):
        for x in range(N):
            near = lambda r: any(not inside(x + dx, y + dy) for dx in range(-r, r + 1) for dy in range(-r, r + 1) if dx * dx + dy * dy <= r * r)
            if cloud[y][x]: g[y][x] = 1 if near(2) else 0
            elif any(inside(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)): g[y][x] = 0   # gap to the sun
    return g

def info():   # news page: headline bar + text lines; the chart line is live
    g = blank()
    frame(g, 2, 2, 21, 21, 3)
    rect(g, 5, 5, 18, 7)
    rect(g, 5, 10, 18, 10); rect(g, 5, 12, 14, 12)
    return g

def server():  # two rack units; LEDs are live
    g = blank()
    for y0 in (2, 13):
        frame(g, 2, y0, 21, y0 + 8, 2)
        for x in range(12, 18, 2): rect(g, x, y0 + 3, x, y0 + 5)   # vents
    return g

def games():  # gamepad; buttons are live
    g = blank()
    rrect(g, 1, 6, 22, 15, 4)
    disc(g, 6, 16, 5.0); disc(g, 18, 16, 5.0)
    rect(g, 9, 16, 14, 23, 0); rrect(g, 9, 15, 14, 19, 2, 0)
    for y in range(N):   # only the lower lobes may poke below the body
        if y > 20: g[y] = [0] * N
    # d-pad (knocked out)
    rect(g, 4, 10, 8, 10, 0); rect(g, 6, 8, 6, 12, 0)
    return g

def gear(phase):   # 8 teeth; phase 0/1 = half-tooth rotation for the live tick
    g = blank()
    cx = cy = 12
    for y in range(N):
        for x in range(N):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            d = math.hypot(dx, dy)
            a = math.atan2(dy, dx) + phase * math.pi / 8
            tooth = (math.cos(a * 8) > -0.1)
            if d < 8.2 or (tooth and d < 11.2): g[y][x] = 1
    disc(g, cx, cy, 3.4, 0)
    return g

ICONS = [("icon_face_24", face()), ("icon_clock_24", clock()), ("icon_weather_24", weather()),
         ("icon_info_24", info()), ("icon_server_24", server()), ("icon_games_24", games()),
         ("icon_settings_24", gear(0)), ("icon_settings_b_24", gear(1))]

def carr(name, g):
    b = []
    for row in g:
        for xb in range(0, N, 8):
            v = 0
            for i in range(8): v |= row[xb + i] << (7 - i)
            b.append(v)
    lines = ",\n    ".join(", ".join("0x%02X" % v for v in b[i:i + 12]) for i in range(0, len(b), 12))
    return "static const uint8_t PROGMEM %s[] = {\n    %s\n};" % (name, lines)

if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] == "sheet":
        W = len(ICONS) * 30; H = 60
        img = [[0] * W for _ in range(H)]
        for k, (_, g) in enumerate(ICONS):
            for y in range(N):
                for x in range(N):
                    img[y + 3][k * 30 + x + 3] = g[y][x]
                    img[y + 33][k * 30 + x + 3] = 1 - g[y][x]
            for y in range(30, 60):
                for x in range(30):
                    if not (3 <= x - 0 < 27 and 33 <= y < 57): img[y][k * 30 + x] = 1
        with open(sys.argv[2] + ".pbm", "w") as f:
            f.write("P1\n%d %d\n" % (W, H))
            for row in img: f.write(" ".join(map(str, row)) + "\n")
    else:
        for name, g in ICONS: print(carr(name, g))
