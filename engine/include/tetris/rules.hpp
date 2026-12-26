#pragma once

#include <chrono>
#include <cstdint>

namespace tetris {

inline constexpr std::chrono::milliseconds LockDelay{500};
inline constexpr int MaxLockResets = 15;
inline constexpr std::chrono::milliseconds DasDelay{167};
inline constexpr std::chrono::milliseconds ArrInterval{33};
inline constexpr int LinesPerLevel = 10;

// Guideline gravity: seconds per cell = (0.8 - (level - 1) * 0.007) ^ (level - 1),
// capped at level 15.
std::chrono::nanoseconds gravityInterval(int level);

// Soft drop is 20x gravity, but never slower than one cell per 60 Hz frame.
std::chrono::nanoseconds softDropInterval(int level);

// Level increases every LinesPerLevel cleared lines, starting at level 1.
int levelForLines(int lines);

struct ClearContext {
    bool tspin = false;
    bool mini = false;
    int lines = 0;
    bool b2bActive = false; // previous line clear was a difficult clear
    int comboBefore = 0;    // combo count before this clear
    int level = 1;
    bool perfectClear = false;
};

struct ClearScore {
    int base = 0;
    int comboBonus = 0;
    int perfectClearBonus = 0;
    int total = 0;
    bool difficult = false; // this clear is a difficult clear (Tetris / T-Spin with lines)
    bool b2bActive = false; // back-to-back state after this clear
    int comboAfter = 0;
};

ClearScore scoreClear(const ClearContext& ctx);

} // namespace tetris
