# ascii_animation

A terminal ASCII animation in C++ with twelve scenes: plasma, matrix rain, fire, warp starfield, bouncing balls, a spinning 3D donut, Conway's game of life, water ripples, a rotating 3D cube, an audio style equalizer, a spinning DNA helix and a zooming Mandelbrot set.

## Quick start

```
git clone https://github.com/unixlover4000/ascii_animation.git
cd ascii_animation
make run
```

## Requirements

- a C++17 compiler (g++ or clang++)
- make, optional, only if you want to use the Makefile
- a terminal with 256 colour support
- Linux or macOS

## Clone and build

```
git clone https://github.com/unixlover4000/ascii_animation.git
cd ascii_animation
g++ -std=c++17 -O2 ascii_animation.cpp -o ascii_animation
```

or with make:

```
make
```

## Run

```
./ascii_animation
```

or build and run in one step:

```
make run
```

To start on a specific scene (0 to 11):

```
./ascii_animation 2
```

## Controls

| key | action |
| --- | --- |
| space or `n` | next scene |
| `p` | previous scene |
| `r` | restart the current scene |
| `q` or Ctrl+C | quit |

Scenes advance on their own every 12 seconds. The animation fits your terminal size, so a larger window gives a bigger scene.

## Scenes

0. plasma
1. matrix rain
2. fire
3. warp
4. bouncing balls
5. donut
6. game of life
7. ripples
8. cube
9. equalizer
10. dna helix
11. mandelbrot

## Troubleshooting

- colours look wrong or missing: use a 256 colour terminal, for example `TERM=xterm-256color ./ascii_animation`
- the screen looks garbled after quitting: run `reset` in your terminal
- the output wraps or looks cut off: enlarge the window, the minimum size is 20 columns by 6 rows
- a scene looks stuck or empty: press `r` to restart it
