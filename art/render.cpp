// Offline renderer for the plugin's artwork: the amp, the knob frames and the
// toggle switch are height fields lit by a photo-studio environment.
// render head mask.pgm out.pam samples ink.pgm plate [tall], or knob|lever|selector|lamp|turns|tape|cloth|gold|black
// (lengths are in window points)
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <tuple>
#include <vector>
using std::max;
using std::min;
struct V {
    float x = 0, y = 0, z = 0;
};
static V operator+(V a, V b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
static V operator-(V a, V b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
static V operator*(V a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
static V operator*(V a, V b) {
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}
static float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
static V norm(V a) {
    return a * (1 / std::sqrt(dot(a, a)));
}
static float mix(float a, float b, float t) {
    return a + (b - a) * t;
}
static float smooth(float a, float b, float x) {
    x = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return x * x * (3 - 2 * x);
}
static uint32_t hash(int x, int y, int s = 0) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(s) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static float rnd(int x, int y, int s = 0) {
    return float(hash(x, y, s) & 0xffffff) / 16777216.f;
}
static float noise(float x, float y, int s = 0) {
    const int i = int(std::floor(x)), j = int(std::floor(y));
    float u = x - i, v = y - j;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    return mix(mix(rnd(i, j, s), rnd(i + 1, j, s), u), mix(rnd(i, j + 1, s), rnd(i + 1, j + 1, s), u), v);
}
static float fbm(float x, float y, int s = 0) {
    return .5f * noise(x, y, s) + .25f * noise(2 * x, 2 * y, s + 1) + .15f * noise(4 * x, 4 * y, s + 2) +
           .1f * noise(8 * x, 8 * y, s + 3);
}

struct Mat {
    V diffuse, f0;
    float ax = .4f, ay = .4f;
    V glow;
    bool spun = false;
};
struct Point {
    float h = 0;
    int m = 0;
};
enum {
    Wall,
    Tolex,
    Cloth,
    Piping,
    Gold,
    Black,
    Logo,
    Plastic,
    Steel,
    Strap,
    Dark,
    Cap,
    Pointer,
    Chrome,
    Tape,
    LedOn,
    LedOff,
    LedAmber,
    Paint0,
    Paint1,
    Paint2,
    Paint3,
    Paint4,
    Count
};
static Mat mats[Count];
static float gCx = 0, gCy = 0; // what the camera looks at

static void setup() {
    const V d{.04f, .04f, .04f};
    mats[Wall] = {{.020f, .012f, .008f}, {.02f, .02f, .02f}, .7f, .7f};
    mats[Tolex] = {{.014f, .0135f, .013f}, d, .36f, .36f};
    mats[Cloth] = {{.012f, .0115f, .011f}, {.03f, .03f, .03f}, .62f, .62f};
    mats[Piping] = {{.66f, .63f, .56f}, d, .3f, .3f};
    mats[Gold] = {{.02f, .012f, .003f}, {.84f, .58f, .23f}, .055f, .26f};
    if (std::getenv("SILVER")) {
        mats[Gold].diffuse = {.012f, .012f, .012f};
        mats[Gold].f0 = {.66f, .655f, .64f};
    } // panel finish, AFD100 style
    mats[Black] = {{.006f, .006f, .006f}, {.045f, .042f, .04f}, .09f, .34f};
    mats[Logo] = {{.78f, .76f, .70f}, d, .2f, .2f};
    mats[Plastic] = {{.012f, .012f, .012f}, d, .17f, .17f};
    mats[Steel] = {{.02f, .02f, .02f}, {.72f, .7f, .66f}, .2f, .2f};
    mats[Strap] = {{.013f, .012f, .012f}, d, .32f, .32f};
    mats[Dark] = {{.002f, .002f, .002f}, {.01f, .01f, .01f}, .6f, .6f};
    mats[Cap] = {{.02f, .02f, .02f}, {.80f, .77f, .71f}, .05f, .34f, {}, true};
    mats[Pointer] = {{.8f, .78f, .72f}, d, .35f, .35f};
    mats[Tape] = {{.70f, .655f, .53f}, d, .5f, .5f};
    mats[LedOn] = {{.5f, .02f, .01f}, d, .08f, .08f, {1.1f, .06f, .03f}};
    const V coat[] = {{.055f, .016f, .075f},
                      {.010f, .010f, .011f},
                      {.26f, .016f, .010f},
                      {.010f, .062f, .105f},
                      {.21f, .085f, .010f}}; // powder coat, one colour per pedal
    for (int i = 0; i < 5; ++i)
        mats[Paint0 + i] = {coat[i], d, .27f, .27f};
    mats[LedAmber] = {{.5f, .2f, .02f}, d, .08f, .08f, {1.f, .42f, .04f}};
    mats[LedOff] = {{.09f, .006f, .005f}, d, .08f, .08f};
    mats[Chrome] = {{.01f, .01f, .01f}, {.78f, .77f, .75f}, .09f, .09f};
}
// Studio: big key softbox above left, warm strip on the right, cards behind the camera.
static V sky(V d) {
    auto box = [&](V c, float w, float soft) {
        return smooth(std::cos(w + soft), std::cos(w), dot(d, norm(c)));
    };
    V l = V{1.f, .93f, .84f} * (7.5f * box({-.5f, -.95f, .62f}, .42f, .3f));
    l = l + V{1.f, .72f, .45f} * (3.2f * box({1.f, -.35f, .4f}, .25f, .3f));
    l = l + V{.75f, .85f, 1.f} * (.9f * box({-1.f, .15f, .3f}, .25f, .35f));
    if (d.z > 0) {
        auto card = [&](float x, float w) {
            const float t = (d.x - x) / w;
            return std::exp(-t * t);
        };
        const float up = std::exp(-(d.y + .1f) * (d.y + .1f) / .22f);
        l = l + V{1.f, .92f, .82f} *
                    (up * (.16f + .85f * card(-.24f, .10f) + .30f * card(.02f, .05f) + .62f * card(.25f, .07f)));
    }
    return l + V{.10f, .085f, .075f} * (.6f - .5f * d.y);
}
static float box(float x, float y, float x0, float y0, float x1, float y1,
                 float r) { // signed distance, negative inside
    const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, qx = std::abs(x - cx) - (x1 - x0) / 2 + r,
                qy = std::abs(y - cy) - (y1 - y0) / 2 + r;
    return min(max(qx, qy), 0.f) + std::hypot(max(qx, 0.f), max(qy, 0.f)) - r;
}
static float round_(float depth, float r) {
    if (depth >= r)
        return 0;
    const float t = 1 - max(depth, 0.f) / r;
    return -r * (1 - std::sqrt(max(0.f, 1 - t * t)));
} // drop near an edge
static float leather(float x, float y) { // pebbled vinyl
    x += 1.6f * noise(x * .22f, y * .22f, 7);
    y += 1.6f * noise(x * .22f, y * .22f, 8);
    const float s = .36f;
    x *= s;
    y *= s * 1.15f;
    const int i = int(std::floor(x)), j = int(std::floor(y));
    float a = 9, b = 9;
    for (int v = -1; v <= 1; ++v)
        for (int u = -1; u <= 1; ++u) {
            const float px = i + u + rnd(i + u, j + v, 1), py = j + v + rnd(i + u, j + v, 2),
                        q = std::hypot(px - x, py - y);
            if (q < a) {
                b = a;
                a = q;
            } else
                b = min(b, q);
        }
    return .62f * smooth(0, .42f, b - a) + .25f * noise(x * 3.1f, y * 3.1f, 3);
}
static float weave(float x, float y) {
    const float p = 2.6f;
    const int i = int(std::floor(x / p)), j = int(std::floor(y / p));
    const float u = x / p - i - .5f, v = y / p - j - .5f;
    const bool over = (i + j) & 1;
    const float a = over ? u : v, l = over ? v : u;
    return .85f * std::sqrt(max(0.f, 1 - 3.2f * a * a)) * (1 - 1.1f * l * l) + .25f * rnd(i, j, 5) +
           .22f * noise(x * 2.3f, y * 2.3f, 6);
}
static void screw(Point& p, float x, float y, float cx, float cy, float base, float angle) {
    const float dx = x - cx, dy = y - cy, r = std::hypot(dx, dy);
    if (r > 5.2f)
        return;
    const float u = dx * std::cos(angle) + dy * std::sin(angle), v = -dx * std::sin(angle) + dy * std::cos(angle);
    p.m = Steel;
    p.h = base + 1.8f * std::sqrt(max(0.f, 1 - r * r / 28.f)) + .3f;
    if ((std::abs(u) < .75f && std::abs(v) < 2.7f) || (std::abs(v) < .75f && std::abs(u) < 2.7f)) {
        p.h -= 1.5f;
        p.m = Dark;
    }
}

// ---- scenes
// Where things are, in window points. The wide sheets belong to the plugin's
// window and to large screens, the tall ones to a phone held upright. The
// controls are laid over them by plugin/Editor.cpp and web/page/layouts.js.
struct Sheet {
    float w, h;
    float edge, frame;                                       // box and white piping, from the sides
    float handle;                                            // half its length
    float headTop, clothBottom, headBottom;                  // the amp
    float cabEdge, cabFrame, cabTop, cabBottom;              // the panel in the cabinet under it
    float presetX, presetY, impulseX, impulseY;              // tapes
    float lampAX, lampBX, lampY, setX, setY;                 // input and output lamps, Set button
    float jackAX, jackBX, jackY;                             // cables
    float boardTop, goldBottom, boardBottom, cableX, cableY; // the footswitch board
    float slotLeft, slotPitchX, slotTop, slotPitchY, tape;   // footswitches, and the tape above them
    int perRow;
    float pedalTop, pedalPitchY;
};
static constexpr Sheet kWide{1120, 724, 40,  72,  186, 84,  306, 482, 26,  62,   512, 668, 962,
                             282,  787, 600, 161, 489, 538, 166, 643, 884, 1008, 588, 66,  168,
                             700,  985, 134, 176, 192, 340, 246, 104, 5,   196,  0};
static constexpr Sheet kTallAmp{480, 1180, 12,  38,  150, 84,  246, 672, 4,   34,  702, 1150,
                                340, 224,  350, 946, 120, 432, 738, 125, 843, 110, 370, 1072};
static constexpr Sheet tallBoard(float height) {
    Sheet s = kTallAmp;
    s.h = height;
    s.edge = 18; // the board's own box sits 6 points further out
    s.frame = 46;
    s.boardTop = 34;
    s.goldBottom = 136;
    s.boardBottom = height - 14;
    s.cableX = 392;
    s.cableY = 102;
    s.slotLeft = 144;
    s.slotPitchX = 192;
    s.slotTop = 252;
    s.slotPitchY = 140;
    s.tape = 84;
    s.perRow = 2;
    s.pedalTop = 156;
    s.pedalPitchY = 464;
    return s;
}
static constexpr Sheet kTallBoard = tallBoard(904), kTallPedals = tallBoard(1592);
static Sheet gSheet = kWide;
static float& W = gSheet.w;
static float& H = gSheet.h;
static std::vector<float> mask;
static int mw = 0, mh = 0; // logo: distance inside the letters, in points
static Point head(float x, float y) {
    const Sheet& s = gSheet;
    Point p;
    p.h = -70 + 1.5f * fbm(x * .02f, y * .02f, 11);
    p.m = Wall;
    // cabinet the amp stands on
    if (const float d = box(x, y, s.cabEdge, s.headBottom, W - s.cabEdge, H + 46, 14); d < 0) {
        p.m = Tolex;
        p.h = 6 + round_(-d, 13) + leather(x + 311, y);
        const float in = box(x, y, s.cabFrame, s.cabTop, W - s.cabFrame, s.cabBottom, 5);
        if (in < 4) {
            p.m = Piping;
            const float q = in - 1.2f;
            p.h = 5 + std::sqrt(max(0.f, 7.8f - q * q));
            if (std::abs(q) > 2.6f) {
                p.m = Dark;
                p.h = 1;
            }
        }
        if (in < -2.2f) {
            p.m = Black;
            p.h = 1 + .02f * noise(x * .05f, y * 6, 21);
            for (float sx : {s.cabFrame + 14, W - s.cabFrame - 14})
                for (float sy : {s.cabTop + 14, s.cabBottom - 14})
                    screw(p, x, y, sx, sy, 1, sx + sy);
        }
    }
    // handle: strap between two steel ends
    if (y < 100) {
        const float t = (x - W / 2) / (s.handle - 16), bow = 62 + 17 * std::pow(std::abs(t), 3.2f), dy = y - bow;
        if (std::abs(t) < 1.06f && std::abs(dy) < 8.5f) {
            p.m = Strap;
            p.h = 22 + 8 * std::sqrt(max(0.f, 1 - dy * dy / 73)) + .5f * leather(x * 1.3f, y * 1.3f) -
                  (std::abs(std::abs(dy) - 5) < .5f ? .8f : 0);
        }
        for (float side : {-1.f, 1.f})
            if (const float d = box(x, y, W / 2 + side * s.handle - 24, 70, W / 2 + side * s.handle + 24, 90, 4);
                d < 0) {
                p.m = Steel;
                p.h = 32 + round_(-d, 5);
            }
    }
    // head
    if (const float d = box(x, y, s.edge, s.headTop, W - s.edge, s.headBottom, 15); d < 0) {
        p.m = Tolex;
        p.h = 40 + round_(-d, 15) + leather(x, y);
        // moulded corner protectors
        const float ex = min(x - s.edge, W - s.edge - x), ey = min(y - s.headTop, s.headBottom - y);
        if (ex < 31 && ey < 31 && ex + ey < 47) {
            const float e = min(min(31 - ex, 31 - ey), (47 - ex - ey) * .7f);
            p.m = Plastic;
            p.h = 40 + round_(-d, 17) + 3.2f * std::sqrt(smooth(0, 5, e)) + .05f * noise(x * 3, y * 3, 9);
            screw(p, x, y, x < W / 2 ? s.edge + 17.5f : W - s.edge - 17.5f,
                  y < (s.headTop + s.headBottom) / 2 ? s.headTop + 17.5f : s.headBottom - 17.5f, 43.4f,
                  x < W / 2 ? .5f : 1.1f);
        }
        const float in = box(x, y, s.frame, s.headTop + 30, W - s.frame, s.headBottom - 26, 7);
        if (in < 5.2f) {
            const float q = in - 1.9f;
            if (std::abs(q) < 3.3f) {
                p.m = Piping;
                p.h = 36 + std::sqrt(max(0.f, 11 - q * q)) + .12f * noise(x * 1.5f, y * 1.5f, 13);
            }
        }
        if (in < -1.4f) {
            if (y < s.clothBottom) {
                p.m = Cloth;
                p.h = 27 + weave(x, y) + 1.0f * noise(x * .012f, y * .02f, 14);
            } else if (y < s.clothBottom + 5.5f) {
                p.m = Piping;
                const float q = y - s.clothBottom - 2.8f;
                p.h = 29 + std::sqrt(max(0.f, 7.6f - q * q));
            } else {
                p.m = Gold;
                const float e = min(min(-in - 1.4f, y - s.clothBottom - 5.5f), 60.f);
                p.h = 28 + round_(e, 1.4f);
                for (float sx : {s.frame + 12, W - s.frame - 12})
                    for (float sy : {s.clothBottom + 19, s.headBottom - 40})
                        screw(p, x, y, sx, sy, 28, sx * .7f + sy);
            }
        }
    }
    if (mw && y > s.headTop + 32 && y < s.clothBottom - 2) { // logo on two studs, clear of the cloth
        const float u = x / W * mw, v = y / H * mh;
        const int i = std::clamp(int(u), 0, mw - 2), j = std::clamp(int(v), 0, mh - 2);
        const float a = u - i, b = v - j;
        const float e = mix(mix(mask[j * mw + i], mask[j * mw + i + 1], a),
                            mix(mask[(j + 1) * mw + i], mask[(j + 1) * mw + i + 1], a), b);
        if (e > 0) {
            p.m = Logo;
            p.h = 37.5f + round_(e, 2.6f);
        }
    }
    return p;
}
// ---- player view: a floor board with two rows of five footswitches
static std::vector<float> inked; // marker writing, 0..1, same size as the logo mask
static float slotX(int i) {
    return gSheet.slotLeft + gSheet.slotPitchX * float(i % gSheet.perRow);
}
static float slotY(int i) {
    return gSheet.slotTop + gSheet.slotPitchY * float(i / gSheet.perRow);
} // switch centre; tape sits 104 above, lamp 52
static thread_local float tTurn = 0;
static bool gLit = false;
static bool gPointer = true; // off: the knob without its white line, which a page can then turn by itself
static constexpr float KS = 84, RW = 60, RH = 96;
static Point knob(float x, float y) {
    x -= KS / 2;
    y -= KS / 2;
    const float r = std::hypot(x, y), a = std::atan2(x, -y) - tTurn;
    Point p{0, -1};
    const float top = 24, rt = 21.5f, rb = 27;
    if (r < rb) {
        const float t = (rb - r) / (rb - rt);
        p.m = Plastic;
        const float flute =
            std::pow(.5f + .5f * std::cos(a * 24), 3.f) * smooth(0, .25f, t) * (1 - smooth(.8f, 1.05f, t));
        p.h = top * smooth(-.12f, 1.02f, t) - 3.4f * flute;
        if (t < .12f)
            p.h = min(p.h, 3.5f);
        if (r < rt)
            p.h = top + round_(rt - r, 2.2f);
        const float off = std::remainder(a, 6.2831853f) * r;
        if (gPointer && std::cos(a) > 0 && std::abs(off) < 1.5f && r > 15.5f) {
            p.m = Pointer;
        }
        if (r < 15.8f) {
            p.m = Dark;
            p.h = top - 1;
        }
        if (r < 15.2f) {
            p.m = Cap;
            p.h = top + 1.1f + round_(15.2f - r, 1.3f) - .5f * (1 - r / 15.2f);
        }
    }
    return p;
}
static Point lever(float x, float y) { // SPDT toggle: washer, hex nut, threaded bushing, bat lever
    Point p{0, -1};
    x -= RW / 2;
    y -= RH / 2;
    const float r = std::hypot(x, y);
    if (r < 16) {
        p.m = Steel;
        p.h = 1.4f + round_(16 - r, 1);
    }
    float hex = 0;
    for (int i = 0; i < 3; ++i) {
        const float a = (i * 60 + 12) * float(M_PI) / 180;
        hex = max(hex, std::abs(x * std::cos(a) + y * std::sin(a)));
    }
    if (hex < 12) {
        p.m = Chrome;
        p.h = 6.5f + round_(12 - hex, .8f) - 1.6f * smooth(11.2f, 14, r);
    }
    if (r < 8.2f) {
        p.m = Chrome;
        p.h = 11 + round_(8.2f - r, 1) + .35f * std::cos(r * 5);
    }
    if (r < 5.6f) {
        p.m = Dark;
        p.h = 8;
    }
    const float up = gLit ? -y : y, t = std::clamp(up / 29, 0.f, 1.f), wide = mix(3.1f, 5.6f, smooth(0, 1, t)),
                q = std::hypot(x, up - 29 * t);
    if (q < wide) {
        p.m = Chrome;
        p.h = 15 + 5 * t + std::sqrt(wide * wide - q * q);
    }
    return p;
}

// ---- the amp with every control as hardware: no toolbar, no web widgets
static int gPlate = 0; // 1: the amp with its controls, 3: the pedals; else the footswitch board
static void strip(Point& p, float x, float y, float cx, float cy, float half, float deg, float base,
                  int seed) { // torn masking tape
    const float a = deg * float(M_PI) / 180, u = (x - cx) * std::cos(a) + (y - cy) * std::sin(a),
                v = -(x - cx) * std::sin(a) + (y - cy) * std::cos(a);
    const float tear =
                    2.6f * (noise(v * .55f, float(seed), 71) - .5f) + 1.6f * (noise(v * 1.9f, float(seed), 72) - .5f),
                end = half + (u > 0 ? tear : -tear);
    if (std::abs(u) < end && std::abs(v) < 16) {
        p.m = Tape;
        p.h = base + smooth(end - 14, end, std::abs(u)) * 1.2f + .16f * noise(u * .9f, v * 1.4f, 74) +
              .5f * std::exp(-std::pow((u - 22 + v * .4f) / 1.1f, 2.f));
    }
}
static void lamp(Point& p, float x, float y, float cx, float cy, float rad, float base, int m) {
    const float q = std::hypot(x - cx, y - cy);
    if (q > rad + 2.4f)
        return;
    p.m = Steel;
    p.h = base + 2 + round_(rad + 2.4f - q, 1);
    if (q < rad) {
        p.m = m;
        p.h = base + 1.5f + std::sqrt(max(0.f, rad * rad - q * q)) * .8f;
    }
}
static void jack(Point& p, float x, float y, float cx, float cy, float dir,
                 float base) { // socket, plug and cable leaving down (1) or up (-1)
    const float dx = x - cx, dy = (y - cy) * dir, q = std::hypot(dx, dy);
    float hex = 0;
    for (int i = 0; i < 3; ++i) {
        const float t = (i * 60 + 20) * float(M_PI) / 180;
        hex = max(hex, std::abs(dx * std::cos(t) + dy * std::sin(t)));
    }
    if (q < 17) {
        p.m = Steel;
        p.h = base + 1.5f + round_(17 - q, 1);
    }
    if (hex < 13.5f) {
        p.m = Chrome;
        p.h = base + 6 + round_(13.5f - hex, 1) - 2 * smooth(12.6f, 15.5f, q);
    }
    const float t = std::clamp(dy / 140, 0.f, 1.2f), side = dx - 26 * t * t;
    if (dy > -4 && std::abs(side) < 4.6f) {
        p.m = Strap;
        p.h = max(p.h, base + 9 + 16 * smooth(0, .18f, t) * (1 - smooth(.55f, 1.f, t) * .3f)) +
              std::sqrt(max(0.f, 21.2f - side * side));
    }
    if (const float e = box(dx, dy, -9, -10, 10, 26, 8); e < 0) {
        p.m = Plastic;
        p.h = base + 23 + 1.1f * std::sqrt(max(0.f, 81 - (dx - .5f) * (dx - .5f))) + round_(-e, 3);
        if (std::abs(dy - 16) < 7)
            p.h -= .8f * (.5f + .5f * std::cos((dy - 16) * 2.2f));
    }
}
static Point hardware(float x, float y) {
    const Sheet& s = gSheet;
    Point p = head(x, y);
    const float base = 1;
    strip(p, x, y, s.presetX, s.presetY, 76, -2.2f, 29.2f, 4); // preset name on the cloth
    {
        strip(p, x, y, s.impulseX, s.impulseY, 60, 1.6f, base + .8f, 9); // impulse name
        lamp(p, x, y, s.lampAX, s.lampY, 3.8f, base, LedOff);
        lamp(p, x, y, s.lampBX, s.lampY, 3.8f, base, LedOff);
        if (const float q = std::hypot(x - s.setX, y - s.setY); q < 7.5f) {
            p.m = Steel;
            p.h = base + 2 + round_(7.5f - q, 1);
            if (q < 5) {
                p.m = Plastic;
                p.h = base + 6 + round_(5 - q, 2);
            }
        }
    }
    jack(p, x, y, s.jackAX, s.jackY, 1, base);
    jack(p, x, y, s.jackBX, s.jackY, 1, base);
    return p;
}

static void stomp(Point& p, float dx, float dy, int k, float base) { // footswitch with its lamp above
    if (const float r = std::hypot(dx, dy + 56); r < 9) {
        p.m = Steel;
        p.h = base + 2.5f + round_(9 - r, 1.2f);
        if (r < 6.2f) {
            p.m = LedOff;
            p.h = base + 2 + std::sqrt(max(0.f, 42 - r * r)) * .8f;
        }
    }
    const float r = std::hypot(dx, dy);
    if (r > 34)
        return;
    if (r < 33) {
        p.m = Steel;
        p.h = base + 2 + round_(33 - r, 1.4f);
    }
    float hex = 0;
    for (int i = 0; i < 3; ++i) {
        const float t = (i * 60 + 47 * rnd(k, 6, 61)) * float(M_PI) / 180;
        hex = max(hex, std::abs(dx * std::cos(t) + dy * std::sin(t)));
    }
    if (hex < 25) {
        p.m = Chrome;
        p.h = base + 10 + round_(25 - hex, 1.2f) - 3 * smooth(23.5f, 28.5f, r);
    }
    if (r < 19.5f) {
        p.m = Chrome;
        p.h = base + 15 + .5f * std::cos(r * 3.6f);
    }
    if (r < 17) {
        p.m = Chrome;
        p.h = base + 30 + round_(17 - r, 5) + 2.2f * (1 - r * r / 289);
    }
}
static bool gStrips = true;
static Point board(float x, float y) {
    const Sheet& s = gSheet;
    const float edge = s.edge - 6, frame = s.frame - 8;
    Point p;
    p.h = -70 + 1.5f * fbm(x * .02f, y * .02f, 11);
    p.m = Wall;
    const float d = box(x, y, edge, s.boardTop, W - edge, s.boardBottom, 16);
    if (d >= 0)
        return p;
    p.m = Tolex;
    p.h = 40 + round_(-d, 15) + leather(x + 77, y + 31);
    const float ex = min(x - edge, W - edge - x), ey = min(y - s.boardTop, s.boardBottom - y);
    if (ex < 31 && ey < 31 && ex + ey < 47) {
        const float e = min(min(31 - ex, 31 - ey), (47 - ex - ey) * .7f);
        p.m = Plastic;
        p.h = 40 + round_(-d, 17) + 3.2f * std::sqrt(smooth(0, 5, e));
        screw(p, x, y, x < W / 2 ? edge + 17.5f : W - edge - 17.5f,
              y < (s.boardTop + s.boardBottom) / 2 ? s.boardTop + 17.5f : s.boardBottom - 17.5f, 43.4f,
              x < W / 2 ? .5f : 1.1f);
    }
    const float in = box(x, y, frame, s.boardTop + 28, W - frame, s.boardBottom - 28, 7);
    if (in < 5.2f) {
        const float q = in - 1.9f;
        if (std::abs(q) < 3.3f) {
            p.m = Piping;
            p.h = 36 + std::sqrt(max(0.f, 11 - q * q));
        }
    }
    if (in >= -1.4f)
        return p;
    if (y < s.goldBottom) {
        p.m = Gold;
        p.h = 28 + round_(min(min(-in - 1.4f, s.goldBottom - y), 60.f), 1.4f);
        for (float sx : {frame + 14, W - frame - 14})
            screw(p, x, y, sx, s.goldBottom - 37, 28, sx);
    } else if (y < s.goldBottom + 5.5f) {
        p.m = Piping;
        const float q = y - s.goldBottom - 2.8f;
        p.h = 29 + std::sqrt(max(0.f, 7.6f - q * q));
        return p;
    } else {
        p.m = Black;
        p.h = 27 + .02f * noise(x * .05f, y * 6, 21);
        for (float sx : {frame + 14, W - frame - 14})
            for (float sy : {s.goldBottom + 20, s.boardBottom - 42})
                screw(p, x, y, sx, sy, 27, sx + sy);
    }
    if (mw && y > s.goldBottom - 68 && y < s.goldBottom - 2) { // small raised logo on the gold strip
        const float u = x / W * mw, v = y / H * mh;
        const int i = std::clamp(int(u), 0, mw - 2), j = std::clamp(int(v), 0, mh - 2);
        const float a = u - i, b = v - j;
        const float e = mix(mix(mask[j * mw + i], mask[j * mw + i + 1], a),
                            mix(mask[(j + 1) * mw + i], mask[(j + 1) * mw + i + 1], a), b);
        if (e > 0) {
            p.m = Plastic;
            p.h = 31 + round_(e, 1.4f);
        }
    }
    if (gStrips)
        for (int k = 0; k < 10; ++k) {
            const float cx = slotX(k), cy = slotY(k), dx = x - cx, dy = y - cy;
            if (std::abs(dx) > 96 || dy > 60 || dy < -140)
                continue;
            // torn tape, each strip at its own angle
            const float a = (rnd(k, 3, 61) > .5f ? 1.f : -1.f) * (1.1f + 1.7f * rnd(k, 4, 61)) * float(M_PI) / 180,
                        tx = dx - 3 * (rnd(k, 5, 61) - .5f), ty = dy + s.tape;
            const float u = tx * std::cos(a) + ty * std::sin(a), v = -tx * std::sin(a) + ty * std::cos(a);
            const float tear =
                            2.6f * (noise(v * .55f, float(k), 71) - .5f) + 1.6f * (noise(v * 1.9f, float(k), 72) - .5f),
                        half = 82 + (u > 0 ? tear : -tear);
            if (std::abs(u) < half && std::abs(v) < 17.5f) {
                p.m = Tape;
                const float lift = smooth(half - 16, half, std::abs(u)) * (rnd(k, u > 0, 73) > .45f ? 1.6f : .3f);
                p.h = 27.9f + lift + .16f * noise(u * .9f, v * 1.4f, 74) +
                      .5f * std::exp(-std::pow((u - 50 * (rnd(k, 8, 61) - .5f) + v * .4f) / 1.1f, 2.f)) *
                          (rnd(k, 9, 61) > .5f);
            }
            stomp(p, dx, dy, k, 27);
        }
    return p;
}
static Point boardWithCable(float x, float y) {
    Point p = board(x, y);
    jack(p, x, y, gSheet.cableX, gSheet.cableY, -1, 28);
    return p;
}
static float pedalX(int k) { // a fifth one alone on its row stands in the middle
    return gSheet.perRow == 2 && k == 4 ? W / 2 : slotX(k);
}
static float pedalY(int k) {
    return gSheet.pedalTop + gSheet.pedalPitchY * float(k / gSheet.perRow);
}
static Point pedals(float x, float y) { // five stomp boxes on the same board, patched together
    Point p = board(x, y);
    const float base = 27, top = base + 34;
    for (int k = 0; k < 4; ++k) {
        if (k / gSheet.perRow != (k + 1) / gSheet.perRow)
            continue;
        const float a = pedalX(k) + 80, b = pedalX(k + 1) - 80,
                    dy = y - pedalY(k) - 104 - 5 * std::sin((x - a) / (b - a) * float(M_PI));
        if (x > a && x < b && std::abs(dy) < 8) {
            p.m = Strap;
            p.h = base + 10 + std::sqrt(max(0.f, 64 - dy * dy));
        }
    }
    for (int k = 0; k < 5; ++k) {
        const float cx = pedalX(k), cy = pedalY(k);
        const float d = box(x, y, cx - 85, cy, cx + 85, cy + 452, 10);
        if (d >= 0)
            continue;
        p.m = Paint0 + k;
        p.h = top + round_(-d, 8) + .30f * fbm(x * .55f, y * .55f, 91 + k); // hammered finish
        for (float sx : {-74.f, 74.f})
            for (float sy : {12.f, 440.f})
                screw(p, x, y, cx + sx, cy + sy, top, cx + sx * .3f + cy + sy);
        stomp(p, x - cx, y - cy - 396, k, top);
    }
    jack(p, x, y, gSheet.cableX, gSheet.cableY, -1, 28);
    return p;
}
static constexpr float SS = 84, LS = 20;
static Point selector(float x, float y) { // chicken-head knob
    Point p{0, -1};
    const float dx = x - SS / 2, dy = y - SS / 2, u = dx * std::sin(tTurn) - dy * std::cos(tTurn),
                v = dx * std::cos(tTurn) + dy * std::sin(tTurn), q = std::hypot(dx, dy);
    if (q < 21) {
        p.m = Plastic;
        p.h = 9 + round_(21 - q, 4);
    }
    const float w =
        u > 0 ? mix(9.5f, 2.2f, std::clamp(u / 33, 0.f, 1.f)) : mix(9.5f, 6.5f, std::clamp(-u / 24, 0.f, 1.f));
    if (u < 33 && u > -24 && std::abs(v) < w) {
        p.m = Plastic;
        const float e = min(w - std::abs(v), min(33 - u, u + 24));
        p.h = 24 + round_(e, 4) - (u > 0 ? .22f * u : 0);
        if (std::abs(v) < .9f && u > 6)
            p.m = Pointer;
    }
    return p;
}
static int gLamp = 0;
static float gLampR = 3.8f;
static Point lampSprite(float x, float y) {
    Point p{0, -1};
    lamp(p, x, y, LS / 2, LS / 2, gLampR, 0, gLamp);
    return p;
}

struct Image {
    int w, h;
    std::vector<float> px;
};
template <class Scene>
static Image render(Scene scene, float ptsW, float ptsH, int over, int out, int spp, bool sprite) {
    const float S = float(over * out);
    const int w = int(ptsW * S), h = int(ptsH * S);
    std::vector<float> z(size_t(w) * h);
    std::vector<int8_t> id(z.size());
    const int T = 8;
    auto rows = [&](int n, auto f) {
        if (sprite) {
            for (int y = 0; y < n; ++y)
                f(y);
            return;
        }
        std::vector<std::thread> ts;
        for (int t = 0; t < T; ++t)
            ts.emplace_back([=] {
                for (int y = t; y < n; y += T)
                    f(y);
            });
        for (auto& t : ts)
            t.join();
    };
    rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const Point p = scene((x + .5f) / S, (y + .5f) / S);
            z[size_t(y) * w + x] = p.h;
            id[size_t(y) * w + x] = int8_t(p.m);
        }
    });
    float peak = -1e9f;
    for (float v : z)
        peak = max(peak, v);
    const int W2 = w / over, H2 = h / over;
    Image im{W2, H2, std::vector<float>(size_t(W2) * H2 * 4)};
    auto at = [&](float x, float y) {
        const int i = int(x), j = int(y);
        return (i < 0 || j < 0 || i >= w || j >= h) ? -1e9f : z[size_t(j) * w + i];
    };
    rows(H2, [&](int Y) {
        uint32_t s = hash(Y, 77) | 1;
        auto R = [&] {
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            return float(s >> 8) / 16777216.f;
        };
        for (int X = 0; X < W2; ++X) {
            V sum;
            float alpha = 0;
            for (int sy = 0; sy < over; ++sy)
                for (int sx = 0; sx < over; ++sx) {
                    const int x = X * over + sx, y = Y * over + sy;
                    const size_t k = size_t(y) * w + x;
                    const int m = id[k];
                    const float h0 = z[k];
                    auto trace = [&](V d, bool& hit, V& tint) -> V { // light arriving along d
                        hit = false;
                        float t = .35f + .5f * R();
                        while (t < 170) {
                            const float zz = h0 + d.z * t;
                            if (zz > peak)
                                break;
                            const float gx = x + d.x * t * S, gy = y + d.y * t * S;
                            const float g = at(gx, gy);
                            if (g > zz + .02f && zz > g - 45) {
                                hit = true;
                                const int c = id[size_t(int(gy)) * w + int(gx)];
                                tint = c < 0 ? V{.1f, .08f, .05f} : mats[c].diffuse + mats[c].f0 * .4f;
                                break;
                            }
                            t += .3f + t * .13f;
                        }
                        return hit ? tint * .32f : sky(d);
                    };
                    if (m < 0) { // panel under a sprite: only its shadow is kept
                        float open = 0, all = 0;
                        for (int i = 0; i < spp; ++i) {
                            const float u = R(), f = 6.2831853f * R(), q = std::sqrt(u);
                            const V d{q * std::cos(f), q * std::sin(f), std::sqrt(1 - u)};
                            bool hit;
                            V c;
                            const V l = sky(d);
                            const float e = l.x + l.y + l.z;
                            trace(d, hit, c);
                            all += e;
                            if (! hit)
                                open += e;
                        }
                        const float ex = (x / S - ptsW / 2) / (ptsW / 2),
                                    ey = (y / S - ptsH / 2) / (ptsH / 2); // fades to nothing inside the frame
                        alpha += .95f * max(0.f, 1 - open / all - .03f) *
                                 (1 - smooth(.72f, .99f,
                                             ptsW == ptsH ? std::hypot(ex, ey)
                                                          : std::pow(ex * ex * ex * ex + ey * ey * ey * ey, .25f)));
                        continue;
                    }
                    const Mat& M = mats[m];
                    auto zc = [&](int i, int j) {
                        i = std::clamp(i, 0, w - 1);
                        j = std::clamp(j, 0, h - 1);
                        const float v = z[size_t(j) * w + i];
                        return std::abs(v - h0) > 2.5f ? h0 : v;
                    };
                    V n = norm({(zc(x - 1, y) - zc(x + 1, y)) * S / 2, (zc(x, y - 1) - zc(x, y + 1)) * S / 2, 1});
                    const float px = x / S, py = y / S;
                    V tx{1, 0, 0};
                    float ax = M.ax, ay = M.ay, shade = 1;
                    if (m == Gold || m == Black) {
                        const float a = noise(px * .035f, py * 5.5f, 31), b = noise(px * .012f, py * 2.1f, 32),
                                    c = noise(px * .3f, py * 9, 33);
                        n = norm(n + V{0, .16f * (a - .5f) + .10f * (b - .5f) + .07f * (c - .5f), 0});
                        shade = .86f + .16f * a + .10f * (fbm(px * .02f, py * .03f, 34) - .5f);
                    }
                    if (M.spun) {
                        const float dx = px - ptsW / 2, dy = py - ptsH / 2, r = std::hypot(dx, dy) + 1e-4f;
                        tx = {-dy / r, dx / r, 0};
                        const float g = noise(r * 7, 0, 41) - .5f;
                        n = norm(n + V{dx / r * .16f * g, dy / r * .16f * g, 0});
                        shade = .88f + .2f * noise(r * 5, 0, 42);
                    }
                    if (m == Tape && ! inked.empty()) {
                        const float q = inked[size_t(std::clamp(int(py / H * mh), 0, mh - 1)) * mw +
                                              std::clamp(int(px / W * mw), 0, mw - 1)];
                        shade = mix(.90f + .16f * noise(px * .7f, py * .9f, 81),
                                    .018f + .02f * noise(px * .5f, py * 2.5f, 82), q);
                    }
                    V paint = M.diffuse;
                    if (m >= Paint0 && m < Count && ! inked.empty()) {
                        const float q = inked[size_t(std::clamp(int(py / H * mh), 0, mh - 1)) * mw +
                                              std::clamp(int(px / W * mw), 0, mw - 1)];
                        paint = paint * (1 - q) + V{.70f, .64f, .52f} * q;
                    }
                    if (m == Wall)
                        shade = .55f + .9f * fbm(px * .013f, py * .013f, 51);
                    tx = norm(tx - n * dot(tx, n));
                    const V ty{n.y * tx.z - n.z * tx.y, n.z * tx.x - n.x * tx.z, n.x * tx.y - n.y * tx.x};
                    const V view = sprite ? norm({0, -.05f, 1}) : norm({(gCx - px) / 1250, (gCy - py) / 1500, 1});
                    V c;
                    for (int i = 0; i < spp; ++i) {
                        bool hit;
                        V tint;
                        {
                            const float u = (i + R()) / spp, f = 6.2831853f * R(), q = std::sqrt(u);
                            const V d = tx * (q * std::cos(f)) + ty * (q * std::sin(f)) + n * std::sqrt(1 - u);
                            if (d.z > 0)
                                c = c + paint * trace(norm(d), hit, tint);
                        }
                        {
                            const float u = min(.995f, (i + R()) / spp), f = 6.2831853f * R(),
                                        q = std::sqrt(u / (1 - u));
                            const V hv = norm(tx * (ax * q * std::cos(f)) + ty * (ay * q * std::sin(f)) + n);
                            const float vh = dot(view, hv);
                            const V d = hv * (2 * vh) - view;
                            if (dot(d, n) > 0 && d.z > 0 && vh > 0) {
                                const float g = std::pow(1 - vh, 5.f);
                                const V F = M.f0 + (V{1, 1, 1} - M.f0) * g;
                                c = c + F * trace(d, hit, tint);
                            }
                        }
                    }
                    c = c * (shade / float(spp)) + M.glow;
                    sum = sum + V{min(c.x, 2.5f), min(c.y, 2.5f), min(c.z, 2.5f)};
                    alpha += 1;
                }
            const float inv = 1.f / float(over * over);
            float* o = &im.px[(size_t(Y) * W2 + X) * 4];
            o[0] = sum.x * inv;
            o[1] = sum.y * inv;
            o[2] = sum.z * inv;
            o[3] = alpha * inv;
        }
    });
    return im;
}
static void save(const Image& im, const char* path) { // premultiplied linear in, straight sRGB out
    FILE* f = std::fopen(path, "wb");
    std::fprintf(f, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", im.w, im.h);
    std::vector<uint8_t> b(im.px.size());
    auto tone = [](float v) {
        v *= 1.15f;
        v = max(0.f, v - .006f);
        v = v * (1 + v / 6.f) / (1 + v * .72f);
        v = v * mix(.55f, 1.f, smooth(0.f, .16f, v));
        v = std::clamp(v, 0.f, 1.f);
        return v < .0031308f ? 12.92f * v : 1.055f * std::pow(v, 1 / 2.4f) - .055f;
    };
    for (size_t i = 0; i < b.size(); i += 4) {
        const float a = im.px[i + 3];
        for (int c = 0; c < 3; ++c)
            b[i + c] =
                uint8_t(std::clamp(255 * tone(a > 0 ? im.px[i + c] / a : 0) + (rnd(int(i), c, 91) - .5f), 0.f, 255.f));
        b[i + 3] = uint8_t(255 * std::clamp(a, 0.f, 1.f) + .5f);
    }
    std::fwrite(b.data(), 1, b.size(), f);
    std::fclose(f);
}
int main(int argc, char** argv) {
    if (argc < 4)
        return 1;
    setup();
    const std::string what = argv[1];
    const int spp = argc > 4 ? atoi(argv[4]) : 12;
    if (what == "head") {
        const int plate = argc > 6 ? atoi(argv[6]) : 0;
        if (argc > 7 && std::string(argv[7]) == "tall")
            gSheet = plate == 1 ? kTallAmp : plate == 3 ? kTallPedals : kTallBoard;
        if (FILE* f = std::fopen(argv[2], "rb")) {
            int top;
            if (std::fscanf(f, "P5 %d %d %d", &mw, &mh, &top) == 3) {
                std::fgetc(f);
                std::vector<uint8_t> b(size_t(mw) * mh);
                if (std::fread(b.data(), 1, b.size(), f) == b.size()) {
                    mask.resize(b.size());
                    const float unit = W / mw;
                    const int r = 14; // distance to the letter edge, brute force over a small window
                    for (int y = 0; y < mh; ++y)
                        for (int x = 0; x < mw; ++x) {
                            if (b[size_t(y) * mw + x] < 128) {
                                mask[size_t(y) * mw + x] = -.3f;
                                continue;
                            }
                            float d = r;
                            for (int j = -r; j <= r; ++j)
                                for (int i = -r; i <= r; ++i) {
                                    const int u = x + i, v = y + j;
                                    if (u >= 0 && v >= 0 && u < mw && v < mh && b[size_t(v) * mw + u] < 128)
                                        d = min(d, std::hypot(float(i), float(j)));
                                }
                            mask[size_t(y) * mw + x] = d * unit;
                        }
                }
            }
            std::fclose(f);
        }
        if (argc > 5) { // player view: the writing comes as a second mask
            if (FILE* f = std::fopen(argv[5], "rb")) {
                int w = 0, h = 0, top;
                if (std::fscanf(f, "P5 %d %d %d", &w, &h, &top) == 3 && w == mw && h == mh) {
                    std::fgetc(f);
                    std::vector<uint8_t> b(size_t(w) * h);
                    if (std::fread(b.data(), 1, b.size(), f) == b.size()) {
                        inked.resize(b.size());
                        for (size_t i = 0; i < b.size(); ++i)
                            inked[i] = float(b[i]) / 255;
                    }
                }
                std::fclose(f);
            }
            gPlate = plate;
            gCx = W / 2;
            gCy = H > W ? H * .4f : gPlate == 1 ? 250 : 380;
            gStrips = gPlate != 3;
            save(gPlate == 3 ? render(pedals, W, H, 2, 2, spp, false)
                 : gPlate    ? render(hardware, W, H, 2, 2, spp, false)
                             : render(boardWithCable, W, H, 2, 2, spp, false),
                 argv[3]);
            return 0;
        }
        gCx = W / 2;
        gCy = 250;
        save(render(head, W, H, 2, 2, spp, false), argv[3]);
    } else if (what == "knob") {
        const int frames = 101, cols = 10, n = int(KS) * 2;
        Image sheet{n * cols, n * 11, std::vector<float>(size_t(n) * cols * n * 11 * 4)};
        std::vector<std::thread> ts;
        const int T = 8;
        std::vector<Image> out(frames);
        for (int t = 0; t < T; ++t)
            ts.emplace_back([&, t] {
                for (int f = t; f < frames; f += T) {
                    const float turn = (-135 + 2.7f * f) * float(M_PI) / 180;
                    out[f] = render(
                        [turn](float x, float y) {
                            tTurn = turn;
                            return knob(x, y);
                        },
                        KS, KS, 3, 2, spp, true);
                }
            });
        for (auto& t : ts)
            t.join();
        for (int f = 0; f < frames; ++f)
            for (int y = 0; y < n; ++y)
                std::memcpy(&sheet.px[((size_t(f / cols) * n + y) * sheet.w + size_t(f % cols) * n) * 4],
                            &out[f].px[size_t(y) * n * 4], size_t(n) * 16);
        save(sheet, argv[3]);
    } else if (what == "turns") {
        // The knob at six steps between one flute and the next: seen in turn, they make it spin.
        constexpr int kSteps = 6, kFlutes = 24;
        gPointer = false;
        for (int step = 0; step < kSteps; ++step) {
            const float turn = 6.2831853f / kFlutes * float(step) / kSteps;
            save(render(
                     [turn](float x, float y) {
                         tTurn = turn;
                         return knob(x, y);
                     },
                     KS, KS, 2, 4, spp, true),
                 (std::string(argv[3]) + std::to_string(step) + ".pam").c_str());
        }
    } else if (what == "tape") { // a loose strip
        save(render(
                 [](float x, float y) {
                     Point p{0, -1};
                     strip(p, x, y, 110, 26, 98, 0, .6f, 31);
                     return p;
                 },
                 220, 52, 2, 3, spp, true),
             argv[3]);
    } else if (what == "cloth" || what == "gold" || what == "black") { // bare materials, to lay a page on
        const int material = what == "cloth" ? Cloth : what == "gold" ? Gold : Black;
        const float w = 1100, h = material == Black ? 260 : 520;
        gCx = w / 2;
        gCy = h * .55f;
        save(render(
                 [material](float x, float y) {
                     return Point{material == Cloth   ? weave(x, y) + noise(x * .012f, y * .02f, 14)
                                  : material == Black ? .02f * noise(x * .05f, y * 6, 21)
                                                      : 0.f,
                                  material};
                 },
                 w, h, 2, 2, spp, false),
             argv[3]);
    } else if (what == "selector") {
        int k = 0;
        for (float deg : {-110.f, -55.f, 0.f, 55.f, 110.f}) {
            const float turn = deg * float(M_PI) / 180;
            save(render(
                     [turn](float x, float y) {
                         tTurn = turn;
                         return selector(x, y);
                     },
                     SS, SS, 4, 2, spp, true),
                 (std::string(argv[3]) + std::to_string(k++) + ".pam").c_str());
        }
    } else if (what == "lamp") {
        for (auto [name, m, rad] :
             {std::tuple{"amber", int(LedAmber), 3.8f}, {"red", int(LedOn), 3.8f}, {"board", int(LedOn), 6.2f}}) {
            gLamp = m;
            gLampR = rad;
            save(render(lampSprite, LS, LS, 4, 2, spp, true), (std::string(argv[3]) + name + ".pam").c_str());
        }
    } else
        for (int lit = 0; lit < 2; ++lit) {
            gLit = lit;
            save(render(lever, RW, RH, 4, 2, spp * 3, true),
                 (std::string(argv[3]) + (lit ? "-lead.pam" : "-clean.pam")).c_str());
        }
}
