#include <chrono>
#include <cmath>
#include <csignal>
#include <deque>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>

constexpr int W = 60;
constexpr int H = 22;
constexpr int FPS = 30;
constexpr size_t TRAIL = 8;
constexpr float GRAVITY = 0.035f;

volatile std::sig_atomic_t running = 1;
void onSignal(int) { running = 0; }

struct Cell {
    char ch = ' ';
    int color = 0;
};

struct Ball {
    float x, y, vx, vy;
    int color;
    std::deque<std::pair<int, int>> trail;
};

struct Star {
    int x, y, phase;
};

int main() {
    std::signal(SIGINT, onSignal);
    std::mt19937 rng(std::random_device{}());
    auto rnd = [&](float lo, float hi) {
        return std::uniform_real_distribution<float>(lo, hi)(rng);
    };

    const int colors[] = {31, 33, 32, 36, 35};
    std::vector<Ball> balls;
    for (int i = 0; i < 5; ++i) {
        float dir = (i % 2) ? 1.0f : -1.0f;
        balls.push_back(Ball{rnd(4, W - 5), rnd(2, H / 2), dir * rnd(0.25f, 0.6f),
                             0.0f, colors[i], {}});
    }

    std::vector<Star> stars;
    for (int i = 0; i < 25; ++i)
        stars.push_back({(int)rnd(1, W - 2), (int)rnd(1, H - 6), (int)rnd(0, 3)});

    const auto frameTime = std::chrono::milliseconds(1000 / FPS);
    long frame = 0;

    std::cout << "\033[?1049h\033[?25l";

    while (running) {
        auto start = std::chrono::steady_clock::now();

        for (auto& b : balls) {
            b.trail.emplace_back((int)b.x, (int)b.y);
            if (b.trail.size() > TRAIL) b.trail.pop_front();

            b.vy += GRAVITY;
            b.x += b.vx;
            b.y += b.vy;

            if (b.x < 1) { b.x = 1; b.vx = -b.vx; }
            if (b.x > W - 2) { b.x = W - 2; b.vx = -b.vx; }
            if (b.y < 1) { b.y = 1; b.vy = -b.vy; }
            if (b.y > H - 2) {
                b.y = H - 2;
                b.vy = -b.vy * 0.97f;
                if (std::fabs(b.vy) < 0.5f) b.vy = -rnd(0.8f, 1.1f);
            }
        }

        std::vector<Cell> grid(W * H);
        auto put = [&](int x, int y, char ch, int color) {
            if (x >= 0 && x < W && y >= 0 && y < H) grid[y * W + x] = {ch, color};
        };

        for (int x = 0; x < W; ++x) { put(x, 0, '-', 90); put(x, H - 1, '-', 90); }
        for (int y = 0; y < H; ++y) { put(0, y, '|', 90); put(W - 1, y, '|', 90); }
        put(0, 0, '+', 90); put(W - 1, 0, '+', 90);
        put(0, H - 1, '+', 90); put(W - 1, H - 1, '+', 90);

        for (const auto& s : stars) {
            bool bright = ((frame / 10 + s.phase) % 3) == 0;
            put(s.x, s.y, bright ? '*' : '.', bright ? 97 : 90);
        }

        // shadows first so balls draw over them
        for (const auto& b : balls) {
            float height = (H - 2) - b.y;
            char ch = height < 4 ? '=' : (height < 10 ? '-' : '.');
            put((int)b.x, H - 2, ch, 90);
        }

        const char trailChars[] = {'.', ':', 'o'};
        for (const auto& b : balls) {
            for (size_t i = 0; i < b.trail.size(); ++i) {
                char ch = trailChars[(i * 3) / b.trail.size()];
                put(b.trail[i].first, b.trail[i].second, ch, b.color);
            }
            put((int)b.x, (int)b.y, 'O', b.color + 60);
        }

        std::string out = "\033[H";
        int current = -1;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                const Cell& c = grid[y * W + x];
                if (c.color != current) {
                    out += "\033[" + std::to_string(c.color) + "m";
                    current = c.color;
                }
                out += c.ch;
            }
            out += "\033[0m\n";
            current = -1;
        }
        out += " frame " + std::to_string(frame) + "   ctrl c to quit\033[K\n";
        std::cout << out << std::flush;

        ++frame;
        std::this_thread::sleep_until(start + frameTime);
    }

    std::cout << "\033[0m\033[?25h\033[?1049l";
    return 0;
}
