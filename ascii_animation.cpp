#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

constexpr int FPS = 30;
constexpr float SCENE_SECONDS = 12.0f;
constexpr float WIPE_SECONDS = 1.4f;

std::mt19937 rng{std::random_device{}()};
float rnd(float lo, float hi) {
    return std::uniform_real_distribution<float>(lo, hi)(rng);
}

struct Cell {
    char ch = ' ';
    int fg = 7;
};

struct Canvas {
    int w = 0, h = 0;
    std::vector<Cell> cells;

    void resize(int nw, int nh) {
        w = nw;
        h = nh;
        cells.assign(w * h, Cell{});
    }
    void clear() { std::fill(cells.begin(), cells.end(), Cell{}); }
    void put(int x, int y, char ch, int fg) {
        if (x >= 0 && x < w && y >= 0 && y < h) cells[y * w + x] = {ch, fg};
    }
    void text(int x, int y, const std::string& s, int fg) {
        for (size_t i = 0; i < s.size(); ++i) put(x + (int)i, y, s[i], fg);
    }
};

// maps 0..1 around a rainbow into the 256 colour cube
int palette(float p) {
    auto chan = [&](float shift) {
        float v = 0.5f + 0.5f * std::sin(p * 6.2832f + shift);
        return std::min(5, (int)(v * 5.99f));
    };
    return 16 + 36 * chan(0.0f) + 6 * chan(2.094f) + chan(4.188f);
}

struct Scene {
    virtual ~Scene() = default;
    virtual const char* name() const = 0;
    virtual void reset(int w, int h) = 0;
    virtual void update(float dt) = 0;
    virtual void draw(Canvas& c) = 0;
};

struct Plasma : Scene {
    int w = 0, h = 0;
    float t = 0;

    const char* name() const override { return "plasma"; }
    void reset(int nw, int nh) override { w = nw; h = nh; t = 0; }
    void update(float dt) override { t += dt; }
    void draw(Canvas& c) override {
        const char ramp[] = " .:-=+*#%@";
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                float fx = x * 0.5f, fy = (float)y;
                float v = std::sin(fx * 0.35f + t) + std::sin(fy * 0.3f + t * 1.3f) +
                          std::sin((fx + fy) * 0.2f + t * 0.7f) +
                          std::sin(std::sqrt(fx * fx + fy * fy) * 0.3f - t * 1.1f);
                float n = (v + 4.0f) / 8.0f;
                c.put(x, y, ramp[(int)(n * 9.99f)], palette(n + t * 0.08f));
            }
        }
    }
};

struct Rain : Scene {
    struct Drop { float y, speed; int len; };
    std::vector<Drop> drops;
    int w = 0, h = 0;
    float t = 0;

    const char* name() const override { return "matrix rain"; }
    void respawn(Drop& d, bool first) {
        d.y = first ? rnd((float)-h, (float)h) : rnd(-h * 0.5f, 0.0f);
        d.speed = rnd(8.0f, 24.0f);
        d.len = (int)rnd(5.0f, std::max(6.0f, h * 0.7f));
    }
    void reset(int nw, int nh) override {
        w = nw; h = nh; t = 0;
        drops.assign(w, Drop{});
        for (auto& d : drops) respawn(d, true);
    }
    void update(float dt) override {
        t += dt;
        for (auto& d : drops) {
            d.y += d.speed * dt;
            if (d.y - d.len > h) respawn(d, false);
        }
    }
    void draw(Canvas& c) override {
        const char set[] = "0123456789abcdef:.<>=+*#";
        const int greens[] = {46, 40, 34, 28, 22};
        for (int x = 0; x < w; ++x) {
            const Drop& d = drops[x];
            int head = (int)d.y;
            for (int i = 0; i < d.len; ++i) {
                int y = head - i;
                if (y < 0 || y >= h) continue;
                unsigned hv = x * 73856093u ^ y * 19349663u ^ (unsigned)(t * 6) * 83492791u;
                char ch = set[hv % (sizeof(set) - 1)];
                int color = i == 0 ? 231 : greens[std::min(4, i * 5 / d.len)];
                c.put(x, y, ch, color);
            }
        }
    }
};

struct Fire : Scene {
    std::vector<float> heat;
    int w = 0, h = 0;

    const char* name() const override { return "fire"; }
    void reset(int nw, int nh) override {
        w = nw; h = nh;
        heat.assign(w * (h + 2), 0.0f);
    }
    void update(float) override {
        for (int row = h; row < h + 2; ++row)
            for (int x = 0; x < w; ++x)
                heat[row * w + x] = rnd(0, 1) < 0.85f ? rnd(0.7f, 1.0f) : rnd(0.0f, 0.4f);
        float decay = 1.6f / h;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                int xl = std::max(x - 1, 0), xr = std::min(x + 1, w - 1);
                float v = (heat[(y + 1) * w + xl] + heat[(y + 1) * w + x] +
                           heat[(y + 1) * w + xr] + heat[(y + 2) * w + x]) / 4.0f;
                heat[y * w + x] = std::max(0.0f, v - rnd(0.0f, 2 * decay));
            }
        }
    }
    void draw(Canvas& c) override {
        const char ramp[] = " .:^*xsS#$@@";
        const int colors[] = {232, 52, 88, 124, 160, 196, 202, 208, 214, 220, 226, 231};
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                int i = std::min(11, (int)(heat[y * w + x] * 12));
                if (i > 0) c.put(x, y, ramp[i], colors[i]);
            }
        }
    }
};

struct Stars : Scene {
    struct Star { float x, y, z; };
    std::vector<Star> stars;
    int w = 0, h = 0;
    float t = 0;

    const char* name() const override { return "warp"; }
    void spawn(Star& s, bool first) {
        s.x = rnd(-1, 1);
        s.y = rnd(-1, 1);
        s.z = first ? rnd(0.05f, 1.0f) : 1.0f;
    }
    void reset(int nw, int nh) override {
        w = nw; h = nh; t = 0;
        stars.assign(220, Star{});
        for (auto& s : stars) spawn(s, true);
    }
    void update(float dt) override {
        t += dt;
        float speed = 0.35f + 0.3f * (0.5f + 0.5f * std::sin(t * 0.8f));
        for (auto& s : stars) {
            s.z -= speed * dt;
            if (s.z <= 0.03f) spawn(s, false);
        }
    }
    void draw(Canvas& c) override {
        for (const auto& s : stars) {
            for (int k = 3; k >= 0; --k) {
                float z = s.z + k * 0.02f;
                int sx = (int)(w * 0.5f + s.x / z * w * 0.25f);
                int sy = (int)(h * 0.5f + s.y / z * h * 0.5f);
                if (sy < 0 || sy >= h) continue;
                if (k == 0) {
                    char ch = s.z > 0.66f ? '.' : (s.z > 0.33f ? '+' : '*');
                    c.put(sx, sy, ch, 244 + (int)((1.0f - s.z) * 11));
                } else {
                    c.put(sx, sy, '.', 238);
                }
            }
        }
    }
};

struct Balls : Scene {
    struct Ball {
        float x, y, vx, vy;
        int color;
        std::deque<std::pair<int, int>> trail;
    };
    std::vector<Ball> balls;
    int w = 0, h = 0;

    const char* name() const override { return "bouncing balls"; }
    void reset(int nw, int nh) override {
        w = nw; h = nh;
        balls.clear();
        const int colors[] = {196, 208, 226, 46, 51, 129, 201};
        for (int i = 0; i < 7; ++i) {
            float dir = (i % 2) ? 1.0f : -1.0f;
            balls.push_back({rnd(2, w - 3.0f), rnd(1, h / 2.0f), dir * rnd(10, 25), 0.0f,
                             colors[i], {}});
        }
    }
    void update(float dt) override {
        for (auto& b : balls) {
            b.trail.emplace_back((int)b.x, (int)b.y);
            if (b.trail.size() > 10) b.trail.pop_front();
            b.vy += 40.0f * dt;
            b.x += b.vx * dt;
            b.y += b.vy * dt;
            if (b.x < 0) { b.x = 0; b.vx = -b.vx; }
            if (b.x > w - 1) { b.x = (float)w - 1; b.vx = -b.vx; }
            if (b.y > h - 2) {
                b.y = (float)h - 2;
                b.vy = -b.vy * 0.95f;
                if (std::fabs(b.vy) < 10.0f) b.vy = -rnd(18, 26);
            }
        }
    }
    void draw(Canvas& c) override {
        for (int x = 0; x < w; ++x) c.put(x, h - 1, '=', 240);
        const char trailChars[] = {'.', ':', 'o'};
        for (const auto& b : balls) {
            for (size_t i = 0; i < b.trail.size(); ++i)
                c.put(b.trail[i].first, b.trail[i].second,
                      trailChars[i * 3 / b.trail.size()], b.color);
            c.put((int)b.x, (int)b.y, 'O', b.color);
        }
    }
};

struct Donut : Scene {
    int w = 0, h = 0;
    float a = 0, b = 0;

    const char* name() const override { return "donut"; }
    void reset(int nw, int nh) override { w = nw; h = nh; a = 0; b = 0; }
    void update(float dt) override {
        a += dt * 1.1f;
        b += dt * 0.7f;
    }
    void draw(Canvas& c) override {
        const char ramp[] = ".,-~:;=!*#$@";
        const int colors[] = {52, 88, 124, 160, 196, 202, 208, 214, 220, 226, 230, 231};
        const float r1 = 1.0f, r2 = 2.0f, k2 = 5.0f;
        float k1 = std::min(w * 0.7f, h * 1.5f);
        std::vector<float> zbuf(w * h, 0.0f);
        float cA = std::cos(a), sA = std::sin(a), cB = std::cos(b), sB = std::sin(b);

        for (float theta = 0; theta < 6.2832f; theta += 0.07f) {
            float ct = std::cos(theta), st = std::sin(theta);
            for (float phi = 0; phi < 6.2832f; phi += 0.02f) {
                float cp = std::cos(phi), sp = std::sin(phi);
                float cx = r2 + r1 * ct, cy = r1 * st;
                float x = cx * (cB * cp + sA * sB * sp) - cy * cA * sB;
                float y = cx * (sB * cp - sA * cB * sp) + cy * cA * cB;
                float z = k2 + cA * cx * sp + cy * sA;
                float ooz = 1.0f / z;
                int xp = (int)(w * 0.5f + k1 * ooz * x);
                int yp = (int)(h * 0.5f - k1 * ooz * y * 0.5f);
                float l = cp * ct * sB - cA * ct * sp - sA * st + cB * (cA * st - ct * sA * sp);
                if (l > 0 && xp >= 0 && xp < w && yp >= 0 && yp < h && ooz > zbuf[yp * w + xp]) {
                    zbuf[yp * w + xp] = ooz;
                    int i = std::clamp((int)(l * 8), 0, 11);
                    c.put(xp, yp, ramp[i], colors[i]);
                }
            }
        }
    }
};

struct Life : Scene {
    std::vector<unsigned char> age, nextAge;
    int w = 0, h = 0, gen = 0, still = 0, lastAlive = -1;
    float acc = 0;

    const char* name() const override { return "game of life"; }
    void seed() {
        for (auto& a : age) a = rnd(0, 1) < 0.28f ? 1 : 0;
        gen = 0;
        still = 0;
        lastAlive = -1;
    }
    void reset(int nw, int nh) override {
        w = nw; h = nh; acc = 0;
        age.assign(w * h, 0);
        nextAge.assign(w * h, 0);
        seed();
    }
    void step() {
        int alive = 0;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                int n = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        if ((dx || dy) && age[((y + dy + h) % h) * w + (x + dx + w) % w]) ++n;
                int i = y * w + x;
                bool on = age[i] > 0;
                if (on && (n == 2 || n == 3)) nextAge[i] = (unsigned char)std::min(age[i] + 1, 255);
                else if (!on && n == 3) nextAge[i] = 1;
                else nextAge[i] = 0;
                if (nextAge[i]) ++alive;
            }
        }
        age.swap(nextAge);
        still = alive == lastAlive ? still + 1 : 0;
        lastAlive = alive;
        ++gen;
        if (alive == 0 || still > 25 || gen > 500) seed();
    }
    void update(float dt) override {
        acc += dt;
        while (acc > 0.08f) {
            acc -= 0.08f;
            step();
        }
    }
    void draw(Canvas& c) override {
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                int a = age[y * w + x];
                if (a == 0) continue;
                if (a == 1) c.put(x, y, '@', 231);
                else if (a < 4) c.put(x, y, '#', 51);
                else if (a < 9) c.put(x, y, 'o', 46);
                else c.put(x, y, '.', 28);
            }
        }
    }
};

struct Ripples : Scene {
    std::vector<float> cur, prev, nxt;
    int w = 0, h = 0;
    float nextDrop = 0;

    const char* name() const override { return "ripples"; }
    void drop() {
        int cx = (int)rnd(2, w - 3.0f), cy = (int)rnd(1, h - 2.0f);
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                int x = cx + dx, y = cy + dy;
                if (x >= 0 && x < w && y >= 0 && y < h) cur[y * w + x] += 6.0f;
            }
    }
    void reset(int nw, int nh) override {
        w = nw; h = nh;
        cur.assign(w * h, 0.0f);
        prev = cur;
        nxt = cur;
        nextDrop = 0;
        drop();
    }
    void update(float dt) override {
        nextDrop -= dt;
        if (nextDrop <= 0) {
            drop();
            nextDrop = rnd(0.8f, 2.0f);
        }
        // horizontal speed is higher because cells are half as wide as tall
        const float cx2 = 0.36f, cy2 = 0.09f, damp = 0.962f;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                int i = y * w + x;
                float l = x > 0 ? cur[i - 1] : cur[i];
                float r = x < w - 1 ? cur[i + 1] : cur[i];
                float u = y > 0 ? cur[i - w] : cur[i];
                float d = y < h - 1 ? cur[i + w] : cur[i];
                float v = 2 * cur[i] - prev[i] + cx2 * (l + r - 2 * cur[i]) + cy2 * (u + d - 2 * cur[i]);
                nxt[i] = v * damp;
            }
        }
        prev.swap(cur);
        cur.swap(nxt);
    }
    void draw(Canvas& c) override {
        const char ramp[] = " .:-=+*#%@";
        const int up[] = {17, 24, 31, 38, 45, 51, 87, 123, 159, 231};
        const int down[] = {17, 17, 18, 19, 20, 21, 27, 33, 39, 45};
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                float v = cur[y * w + x];
                int i = std::min(9, (int)(std::fabs(v) * 3.0f));
                if (i == 0) continue;
                c.put(x, y, ramp[i], v > 0 ? up[i] : down[i]);
            }
        }
    }
};

struct Cube : Scene {
    int w = 0, h = 0;
    float t = 0;

    const char* name() const override { return "cube"; }
    void reset(int nw, int nh) override { w = nw; h = nh; t = 0; }
    void update(float dt) override { t += dt; }

    static void line(Canvas& c, int x0, int y0, int x1, int y1, int color) {
        int dx = std::abs(x1 - x0), dy = std::abs(y1 - y0);
        int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        int err = dx - dy;
        char ch = '#';
        if (dy * 3 < dx) ch = '-';
        else if (dx * 3 < dy) ch = '|';
        else ch = (sx == sy) ? '\\' : '/';
        for (int guard = 0; guard < 400; ++guard) {
            c.put(x0, y0, ch, color);
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 > -dy) { err -= dy; x0 += sx; }
            if (e2 < dx) { err += dx; y0 += sy; }
        }
    }

    void cube(Canvas& c, float size, float a, float b, float g, const int* ramp) {
        const float v[8][3] = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
                               {-1, -1, 1},  {1, -1, 1},  {1, 1, 1},  {-1, 1, 1}};
        const int e[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
                              {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
        float ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b);
        float cg = std::cos(g), sg = std::sin(g);
        int px[8], py[8];
        float pz[8];
        float s = std::min(h * 0.24f, w * 0.12f) * size;
        for (int i = 0; i < 8; ++i) {
            float x = v[i][0], y = v[i][1], z = v[i][2];
            float y1 = y * ca - z * sa, z1 = y * sa + z * ca;
            float x2 = x * cb + z1 * sb, z2 = -x * sb + z1 * cb;
            float x3 = x2 * cg - y1 * sg, y3 = x2 * sg + y1 * cg;
            float f = 5.0f / (5.0f + z2);
            px[i] = (int)std::lround(w * 0.5f + s * 2.0f * f * x3);
            py[i] = (int)std::lround(h * 0.5f + s * f * y3);
            pz[i] = z2;
        }
        for (int i = 0; i < 12; ++i) {
            float depth = (pz[e[i][0]] + pz[e[i][1]]) * 0.5f;
            int shade = std::clamp((int)((1.0f - depth) * 2.5f), 0, 5);
            line(c, px[e[i][0]], py[e[i][0]], px[e[i][1]], py[e[i][1]], ramp[shade]);
        }
        for (int i = 0; i < 8; ++i) c.put(px[i], py[i], 'O', 231);
    }

    void draw(Canvas& c) override {
        // inner cube first so the outer one draws over it
        const int inner[] = {52, 88, 124, 160, 202, 214};
        const int outer[] = {24, 31, 38, 45, 51, 87};
        cube(c, 0.45f, -t * 1.3f, -t * 0.9f, t * 0.5f, inner);
        cube(c, 1.0f, t * 0.9f, t * 0.6f, t * 0.35f, outer);
    }
};

struct Equalizer : Scene {
    std::vector<float> level, peak, hold;
    int w = 0, h = 0;
    float t = 0, beat = 0, nextBeat = 0;

    const char* name() const override { return "equalizer"; }
    void reset(int nw, int nh) override {
        w = nw; h = nh; t = 0; beat = 0; nextBeat = 0;
        int bars = std::max(1, w / 3);
        level.assign(bars, 0.0f);
        peak.assign(bars, 0.0f);
        hold.assign(bars, 0.0f);
    }
    void update(float dt) override {
        t += dt;
        nextBeat -= dt;
        if (nextBeat <= 0) {
            beat = 1.0f;
            nextBeat = 0.5f;
        }
        beat = std::max(0.0f, beat - dt * 2.2f);
        int bars = (int)level.size();
        for (int i = 0; i < bars; ++i) {
            float f = (float)i / bars;
            float low = beat * (1.0f - f) * (1.0f - f);
            float wob = 0.5f + 0.5f * std::sin(t * (2.0f + f * 9.0f) + i * 1.7f);
            float wob2 = 0.5f + 0.5f * std::sin(t * (1.1f + f * 5.0f) - i * 0.9f);
            float spike = rnd(0.0f, 1.0f) < 0.04f ? rnd(0.2f, 0.5f) : 0.0f;
            float tgt = 0.04f + 0.5f * low + 0.45f * wob * wob2 * (0.5f + 0.5f * (1.0f - f)) + spike;
            tgt = std::clamp(tgt, 0.0f, 1.0f);
            float rate = tgt > level[i] ? 18.0f : 5.0f;
            level[i] += (tgt - level[i]) * std::min(1.0f, rate * dt);
            if (level[i] >= peak[i]) { peak[i] = level[i]; hold[i] = 0.35f; }
            else if (hold[i] > 0) hold[i] -= dt;
            else peak[i] = std::max(level[i], peak[i] - dt * 0.6f);
        }
    }
    void draw(Canvas& c) override {
        int bars = (int)level.size();
        int bw = std::max(1, (w / bars) - 1);
        int plot = h - 1;
        for (int i = 0; i < bars; ++i) {
            int x0 = i * (bw + 1) + (w - bars * (bw + 1)) / 2;
            int top = (int)(level[i] * plot);
            for (int k = 0; k < top; ++k) {
                int y = plot - 1 - k;
                float frac = (float)k / std::max(1, plot);
                int color = frac < 0.5f ? 46 : (frac < 0.75f ? 226 : (frac < 0.88f ? 208 : 196));
                for (int dx = 0; dx < bw; ++dx) c.put(x0 + dx, y, '#', color);
            }
            int py = plot - 1 - (int)(peak[i] * plot);
            for (int dx = 0; dx < bw; ++dx) c.put(x0 + dx, py, '=', 231);
            // dim reflection under the floor line
            int refl = std::min(top / 3, 1);
            for (int dx = 0; dx < bw; ++dx) c.put(x0 + dx, plot, refl ? ':' : '.', 240);
        }
    }
};

struct Helix : Scene {
    int w = 0, h = 0;
    float t = 0;

    const char* name() const override { return "dna helix"; }
    void reset(int nw, int nh) override { w = nw; h = nh; t = 0; }
    void update(float dt) override { t += dt; }

    void draw(Canvas& c) override {
        const float freq = 0.13f;
        const float radius = h * 0.33f;
        const float cy = h * 0.5f;
        auto angle = [&](float x) { return x * freq - t * 2.2f; };

        // rungs, every few columns, drawn between the two strands
        for (int x = 1; x < w - 1; x += 3) {
            float s = std::sin(angle((float)x));
            int ya = (int)std::lround(cy + radius * s);
            int yb = (int)std::lround(cy - radius * s);
            if (ya > yb) std::swap(ya, yb);
            for (int y = ya + 1; y < yb; ++y) c.put(x, y, ':', 240);
        }

        // two passes so the nearer half of each strand draws over the far half
        for (int pass = 0; pass < 2; ++pass) {
            for (int strand = 0; strand < 2; ++strand) {
                float phase = strand ? 3.1416f : 0.0f;
                for (float x = 0; x < w; x += 0.25f) {
                    float a = angle(x) + phase;
                    float depth = std::cos(a);
                    bool front = depth >= 0;
                    if (front != (pass == 1)) continue;
                    int y = (int)std::lround(cy + radius * std::sin(a));
                    int color = strand ? (front ? 207 : 90) : (front ? 51 : 24);
                    c.put((int)x, y, front ? 'O' : 'o', color);
                }
            }
        }
    }
};

struct Mandelbrot : Scene {
    int w = 0, h = 0;
    float t = 0;

    const char* name() const override { return "mandelbrot"; }
    void reset(int nw, int nh) override { w = nw; h = nh; t = 0; }
    void update(float dt) override { t += dt; }

    void draw(Canvas& c) override {
        const char ramp[] = " .:-=+*#%@";
        // slow zoom in and back out of the seahorse valley
        float z = 0.5f - 0.5f * std::cos(t * 0.35f);
        float scale = 3.2f * std::exp(-z * 7.0f);
        const float cx = -0.743644f, cy = 0.131826f;
        int maxIter = (int)std::min(160.0f, 40.0f + z * 130.0f);
        float dx = scale / w, dy = dx * 2.0f;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                float re = cx + (x - w * 0.5f) * dx;
                float im = cy + (y - h * 0.5f) * dy;
                float zr = 0, zi = 0;
                int i = 0;
                while (i < maxIter && zr * zr + zi * zi <= 4.0f) {
                    float nr = zr * zr - zi * zi + re;
                    zi = 2 * zr * zi + im;
                    zr = nr;
                    ++i;
                }
                if (i == maxIter) continue;
                float p = (float)i / 28.0f;
                c.put(x, y, ramp[1 + (i % 9)], palette(p * 0.25f + t * 0.05f));
            }
        }
    }
};

volatile std::sig_atomic_t running = 1;
void onSignal(int) { running = 0; }

termios savedTerm;
bool rawOn = false;

void restoreTerminal() {
    if (rawOn) tcsetattr(STDIN_FILENO, TCSANOW, &savedTerm);
    std::fputs("\033[0m\033[?25h\033[?1049l", stdout);
    std::fflush(stdout);
}

void enableRaw() {
    if (tcgetattr(STDIN_FILENO, &savedTerm) != 0) return;
    termios t = savedTerm;
    t.c_lflag &= ~(ICANON | ECHO);
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &t);
    rawOn = true;
}

void termSize(int& cols, int& rows) {
    winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        cols = ws.ws_col;
        rows = ws.ws_row;
    } else {
        cols = 80;
        rows = 24;
    }
    cols = std::max(cols, 20);
    rows = std::max(rows, 6);
}

float smoothstep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float cellNoise(int x, int y) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}

// soft iris from the centre: eased progress, noisy edge, glowing ring
void transition(Canvas& a, const Canvas& b, float t, int rows) {
    const float e = smoothstep(t);
    const float band = 0.22f;
    const float cx = a.w * 0.5f, cy = rows * 0.5f;
    const float maxR = std::sqrt(cx * cx + (cy * 2) * (cy * 2));
    const char ring[] = ".:-=+*#";
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < a.w; ++x) {
            float dx = x + 0.5f - cx, dy = (y + 0.5f - cy) * 2.0f;
            float d = std::sqrt(dx * dx + dy * dy) / maxR;
            float n = cellNoise(x, y);
            float local = (e * (1.0f + band) - d) / band + (n - 0.5f) * 0.25f;
            if (local >= 1.0f) {
                a.cells[y * a.w + x] = b.cells[y * a.w + x];
            } else if (local > 0.0f) {
                bool useNew = n < local;
                Cell c = useNew ? b.cells[y * a.w + x] : a.cells[y * a.w + x];
                if (c.ch == ' ') {
                    float glow = std::sin(local * 3.1416f);
                    if (glow * 1.1f > n)
                        c = {ring[std::min(6, (int)(glow * 6.99f))], 231 - (int)((1.0f - glow) * 6)};
                }
                a.cells[y * a.w + x] = c;
            }
        }
    }
}

std::string render(const Canvas& c) {
    std::string out = "\033[H";
    int current = -1;
    for (int y = 0; y < c.h; ++y) {
        for (int x = 0; x < c.w; ++x) {
            const Cell& cell = c.cells[y * c.w + x];
            if (cell.ch != ' ' && cell.fg != current) {
                out += "\033[38;5;" + std::to_string(cell.fg) + "m";
                current = cell.fg;
            }
            out += cell.ch;
        }
        if (y + 1 < c.h) out += "\r\n";
    }
    out += "\033[0m";
    return out;
}

int main(int argc, char** argv) {
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    std::atexit(restoreTerminal);

    std::vector<std::unique_ptr<Scene>> scenes;
    scenes.push_back(std::make_unique<Plasma>());
    scenes.push_back(std::make_unique<Rain>());
    scenes.push_back(std::make_unique<Fire>());
    scenes.push_back(std::make_unique<Stars>());
    scenes.push_back(std::make_unique<Balls>());
    scenes.push_back(std::make_unique<Donut>());
    scenes.push_back(std::make_unique<Life>());
    scenes.push_back(std::make_unique<Ripples>());
    scenes.push_back(std::make_unique<Cube>());
    scenes.push_back(std::make_unique<Equalizer>());
    scenes.push_back(std::make_unique<Helix>());
    scenes.push_back(std::make_unique<Mandelbrot>());
    const int count = (int)scenes.size();

    int cur = argc > 1 ? std::clamp(std::atoi(argv[1]), 0, count - 1) : 0;
    int next = -1;
    float wipe = 0, sceneTime = 0, fps = FPS;
    int cols = 0, rows = 0;
    Canvas a, b;

    enableRaw();
    std::fputs("\033[?1049h\033[?25l", stdout);

    auto startNext = [&](int dir) {
        next = (cur + dir + count) % count;
        scenes[next]->reset(cols, rows - 1);
        wipe = 0;
    };

    const auto frameTime = std::chrono::microseconds(1000000 / FPS);
    auto last = std::chrono::steady_clock::now() - frameTime;

    while (running) {
        auto start = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(start - last).count();
        last = start;
        dt = std::clamp(dt, 0.001f, 0.1f);
        fps = fps * 0.9f + (1.0f / dt) * 0.1f;

        int nc, nr;
        termSize(nc, nr);
        if (nc != cols || nr != rows) {
            cols = nc;
            rows = nr;
            a.resize(cols, rows);
            b.resize(cols, rows);
            for (auto& s : scenes) s->reset(cols, rows - 1);
            next = -1;
        }

        char key;
        while (read(STDIN_FILENO, &key, 1) == 1) {
            if (key == 'q') running = 0;
            else if ((key == ' ' || key == 'n') && next < 0) startNext(1);
            else if (key == 'p' && next < 0) startNext(-1);
            else if (key == 'r' && next < 0) {
                scenes[cur]->reset(cols, rows - 1);
                sceneTime = 0;
            }
        }

        scenes[cur]->update(dt);
        if (next >= 0) {
            scenes[next]->update(dt);
            wipe += dt / WIPE_SECONDS;
            if (wipe >= 1.0f) {
                cur = next;
                next = -1;
                sceneTime = 0;
            }
        } else {
            sceneTime += dt;
            if (sceneTime > SCENE_SECONDS) startNext(1);
        }

        a.clear();
        scenes[cur]->draw(a);
        if (next >= 0) {
            b.clear();
            scenes[next]->draw(b);
            transition(a, b, wipe, rows - 1);
        }

        std::string timer = next >= 0
            ? "switching"
            : std::to_string((int)std::ceil(SCENE_SECONDS - sceneTime)) + "s left";
        std::string hud = " " + std::string(scenes[next >= 0 ? next : cur]->name()) +
                          "  |  " + timer +
                          "  |  space next   p prev   r restart   q quit  |  " +
                          std::to_string((int)fps) + " fps";
        a.text(0, rows - 1, hud, 244);

        std::fputs(render(a).c_str(), stdout);
        std::fflush(stdout);

        std::this_thread::sleep_until(start + frameTime);
    }
    return 0;
}
