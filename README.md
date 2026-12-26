# Tetris Game

A single-player Tetris implementation in C++20 with a frontend-agnostic engine and two frontends:

- `tetris-sfml` — graphical window using SFML 3
- `tetris-tui` — terminal UI using ncursesw

The engine implements the modern Tetris Guideline ruleset: SRS rotation with wall kicks (including 180°), seeded 7-bag randomizer, hold, 5-piece next queue, ghost piece, lock delay with move resets, DAS/ARR, Guideline gravity, T-Spin detection, back-to-back, combos, perfect clears, and Guideline scoring/levels.

## Layout

```
engine/include/tetris/   public API (types.hpp, rules.hpp, bag.hpp, game.hpp)
engine/src/              engine implementation (static library tetris_engine)
frontends/sfml/          SFML 3 frontend (tetris-sfml)
frontends/terminal/      ncursesw frontend (tetris-tui)
tests/                   Catch2 v3 unit tests (tetris_tests)
assets/                  bundled DejaVu Sans Mono font + license
```

## Engine API

The engine has no dependency on SFML, ncurses, or any I/O. A frontend translates keys into `tetris::Action`s, feeds elapsed time to `update(dt)`, and renders `snapshot()`.

```cpp
#include "tetris/game.hpp"

tetris::Game game(seed);
game.handle(tetris::Action::Confirm);              // start
game.handle(tetris::Action::MoveLeft);             // press
game.handle(tetris::Action::MoveLeftRelease);      // release (stops DAS)
game.update(std::chrono::milliseconds(16));        // gravity, lock delay, DAS/ARR
const tetris::Snapshot& s = game.snapshot();       // board, active, ghost, hold, next, score...
game.reset(newSeed);
```

- `Action`: `MoveLeft`, `MoveRight`, `MoveLeftRelease`, `MoveRightRelease`, `SoftDropOn`, `SoftDropOff`, `HardDrop`, `RotateCW`, `RotateCCW`, `Rotate180`, `Hold`, `Pause`, `Confirm`.
- `Phase`: `Start`, `Playing`, `Paused`, `GameOver`.
- `Snapshot`: board cells (10 × 40, y = 0 at the bottom, visible rows 0–19, hidden spawn buffer 20–39), active piece cells, ghost cells, hold, next 5, score, lines, level, phase, combo, b2b.
- `PieceBag` (in `tetris/bag.hpp`) is the seeded 7-bag randomizer.
- `tetris/rules.hpp` exposes the pure scoring/gravity functions (`scoreClear`, `gravityInterval`, `softDropInterval`, `levelForLines`).

## Rules

- **Board**: 10 columns × 20 visible rows + 20 hidden rows above for spawning. Game over on block-out (spawn overlap) or lock-out (piece locks entirely above the visible field).
- **Rotation**: SRS with wall kicks; 180° rotation uses a small kick set. O does not rotate.
- **Randomizer**: seeded 7-bag.
- **Hold**: once per piece.
- **Lock delay**: 500 ms, reset on successful move/rotate up to 15 times; moving down to a new lowest row resets the counter.
- **DAS/ARR**: 167 ms / 33 ms.
- **Gravity**: `(0.8 - (level - 1) * 0.007) ^ (level - 1)` seconds per cell, capped at level 15. Soft drop is 20× gravity, at least one cell per 60 Hz frame.
- **Level**: advances every 10 cleared lines.
- **Scoring** (× level): Single 100, Double 300, Triple 500, Tetris 800; T-Spin no-line 400 (mini 100), T-Spin Single 800 (mini 200), Double 1200, Triple 1600; Back-to-Back ×1.5 on difficult clears (Tetris / T-Spin with lines); combo 50 × combo × level; soft drop 1/cell, hard drop 2/cell; Perfect Clear 800/1200/1800/2000 for 1–4 lines.

## Controls

| Action | SFML (`tetris-sfml`) | Terminal (`tetris-tui`) |
| --- | --- | --- |
| Move left / right | ← / → | `a` / `d` or ← / → |
| Soft drop | ↓ (hold) | `s` or ↓ (hold) |
| Hard drop | Space | Space |
| Rotate CW | ↑ or `x` | `w` or ↑ |
| Rotate CCW | `z` or Ctrl | `q` |
| Rotate 180° | `a` | `e` |
| Hold | `c` or Shift | `c` |
| Pause | `p` or Esc | `p` |
| Start / resume | Enter or any move key | Enter or any move key |
| Restart | `r` | `r` |
| Quit | close window | `x` |

The terminal frontend needs at least a 64×24 terminal. The SFML frontend loads `assets/DejaVuSansMono.ttf` from the source tree (path baked in at configure time).

## Build

Requirements: CMake ≥ 3.24, Ninja (or Make), a C++20 compiler, ncursesw development files, and the X11/OpenGL development libraries SFML needs. SFML 3.0.2 and Catch2 v3.9.1 are fetched by CMake (`FetchContent`), so the first configure needs network access.

On Fedora:

```sh
sudo dnf install gcc-c++ cmake ninja-build ncurses-devel \
    libX11-devel libXcursor-devel libXi-devel libXrandr-devel libXext-devel \
    libXrender-devel libXfixes-devel freetype-devel libxkbcommon-devel systemd-devel
```

Configure, build, test, run:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/frontends/sfml/tetris-sfml
./build/frontends/terminal/tetris-tui
```

## Tests

`tests/` uses Catch2 v3 and exercises the engine headlessly (no SFML/ncurses), covering the 7-bag randomizer, gravity/soft-drop timing, level progression, scoring (line clears, T-Spins, B2B, combos, perfect clears), rotation and wall kicks, hold, lock delay and its 15 resets, pause, line clears, and top-out.
