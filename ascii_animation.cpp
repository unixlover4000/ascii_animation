// Build:  g++ -std=c++17 -O2 ascii_animation.cpp -o ascii_animation
// Run:    ./ascii_animation      (Ctrl+C to quit)

#include <chrono>
#include <csignal>
#include <deque>
#include <iostream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

constexpr int WIDTH = 40;
constexpr int HEIGHT = 14;
constexpr int FPS = 20;
constexpr size_t TRAIL_LENGTH = 4;

volatile std::sig_atomic_t g_running = 1;

void handleSignal(int) { g_running = 0; }

std::string renderFrame(const std::deque<std::pair<int, int>>& trail,
                        int ballX, int ballY, long frame) {
    std::vector<std::string> grid(HEIGHT, std::string(WIDTH, ' '));

    // Border
    for (int x = 0; x < WIDTH; ++x) {
        grid[0][x] = '-';
        grid[HEIGHT - 1][x] = '-';
    }
    for (int y = 0; y < HEIGHT; ++y) {
        grid[y][0] = '|';
        grid[y][WIDTH - 1] = '|';
    }
    grid[0][0] = grid[0][WIDTH - 1] = '+';
    grid[HEIGHT - 1][0] = grid[HEIGHT - 1][WIDTH - 1] = '+';

    // Trail (oldest = faintest)
    const char trailChars[] = {'.', ':', 'o'};
    for (size_t i = 0; i < trail.size(); ++i) {
        size_t idx = (i * 3) / TRAIL_LENGTH;  // map position in trail to a char
        grid[trail[i].second][trail[i].first] = trailChars[idx];
    }

    // Ball
    grid[ballY][ballX] = 'O';

    // Join rows + a little status line with a spinner
    std::string out;
    for (const auto& row : grid) {
        out += row;
        out += '\n';
    }
    const char spinner[] = {'|', '/', '-', '\\'};
    out += " " + std::string(1, spinner[frame % 4]) + " frame " +
           std::to_string(frame) + "   (Ctrl+C to quit)\n";
    return out;
}

int main() {
    std::signal(SIGINT, handleSignal);

    int x = 5, y = 3;      // ball position
    int dx = 1, dy = 1;    // ball velocity
    long frame = 0;
    std::deque<std::pair<int, int>> trail;

    const auto frameTime = std::chrono::milliseconds(1000 / FPS);

    std::cout << "\033[2J"     // clear screen
              << "\033[?25l";  // hide cursor

    while (g_running) {
        auto start = std::chrono::steady_clock::now();

        // moves cursor to top-left and overwrite the previous frame
        std::cout << "\033[H" << renderFrame(trail, x, y, frame) << std::flush;

        // Update trail
        trail.emplace_back(x, y);
        if (trail.size() > TRAIL_LENGTH) trail.pop_front();

        // updates ball bouncing off the inside of the border
        x += dx;
        y += dy;
        if (x <= 1 || x >= WIDTH - 2) dx = -dx;
        if (y <= 1 || y >= HEIGHT - 2) dy = -dy;
        ++frame;

        // Sleep
        std::this_thread::sleep_until(start + frameTime);
    }

    std::cout << "\033[?25h"  // show cursor again
              << "\nBye!\n";
    return 0;
}
