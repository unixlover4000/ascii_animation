# ascii_animation

A terminal ASCII animation in C++ with five scenes: plasma, matrix rain, fire, warp starfield and bouncing balls.

## Requirements

- a C++17 compiler (g++ or clang++)
- a terminal with 256 colour support
- Linux or macOS

## Clone and build

```
git clone https://github.com/unixlover4000/ascii_animation.git
cd ascii_animation
g++ -std=c++17 -O2 ascii_animation.cpp -o ascii_animation
```

## Run

```
./ascii_animation
```

To start on a specific scene (0 to 4):

```
./ascii_animation 2
```

## Controls

| key | action |
| --- | --- |
| space or `n` | next scene |
| `p` | previous scene |
| `q` or Ctrl+C | quit |

Scenes advance on their own every 12 seconds. The animation fits your terminal size, so a larger window gives a bigger scene.

## Scenes

0. plasma
1. matrix rain
2. fire
3. warp
4. bouncing balls
