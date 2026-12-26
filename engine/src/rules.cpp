#include "tetris/rules.hpp"

#include <algorithm>
#include <cmath>

namespace tetris {

std::chrono::nanoseconds gravityInterval(int level) {
    const int l = std::clamp(level, 1, 15);
    const double seconds = std::pow(0.8 - (l - 1) * 0.007, l - 1);
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::duration<double>(seconds));
}

std::chrono::nanoseconds softDropInterval(int level) {
    const auto gravity = gravityInterval(level);
    const auto twentyG = gravity / 20;
    const auto oneFrame = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::duration<double>(1.0 / 60.0));
    return std::max(twentyG, oneFrame);
}

int levelForLines(int lines) {
    return lines / LinesPerLevel + 1;
}

ClearScore scoreClear(const ClearContext& ctx) {
    ClearScore result;
    const int lines = ctx.lines;

    int base = 0;
    bool difficult = false;

    if (ctx.tspin) {
        if (ctx.mini && lines <= 1) {
            base = (lines == 0) ? 100 : 200;
        } else {
            switch (lines) {
            case 0: base = 400; break;
            case 1: base = 800; break;
            case 2: base = 1200; break;
            case 3: base = 1600; break;
            default: base = 1600; break;
            }
        }
        difficult = lines > 0;
    } else {
        switch (lines) {
        case 1: base = 100; break;
        case 2: base = 300; break;
        case 3: base = 500; break;
        case 4: base = 800; break;
        default: base = 0; break;
        }
        difficult = (lines == 4);
    }

    base *= ctx.level;
    if (difficult && ctx.b2bActive) {
        base = base * 3 / 2;
    }
    result.base = base;
    result.difficult = difficult;

    if (lines > 0) {
        result.comboAfter = ctx.comboBefore + 1;
        result.comboBonus = 50 * result.comboAfter * ctx.level;
        result.b2bActive = difficult;
    } else {
        result.comboAfter = 0;
        result.comboBonus = 0;
        result.b2bActive = ctx.b2bActive;
    }

    if (ctx.perfectClear && lines > 0) {
        static constexpr int kPerfectClear[5] = {0, 800, 1200, 1800, 2000};
        result.perfectClearBonus = kPerfectClear[std::min(lines, 4)] * ctx.level;
    }

    result.total = result.base + result.comboBonus + result.perfectClearBonus;
    return result;
}

} // namespace tetris
