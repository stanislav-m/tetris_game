#pragma once

#include <array>
#include <cstdint>

namespace tetris {

inline constexpr int BoardWidth = 10;
inline constexpr int VisibleHeight = 20;
inline constexpr int HiddenHeight = 20;
inline constexpr int BoardHeight = VisibleHeight + HiddenHeight;
inline constexpr int NextCount = 5;

enum class PieceType : std::uint8_t { None, I, O, T, S, Z, J, L };

enum class Phase : std::uint8_t { Start, Playing, Paused, GameOver };

enum class Action : std::uint8_t {
    MoveLeft,
    MoveRight,
    MoveLeftRelease,
    MoveRightRelease,
    SoftDropOn,
    SoftDropOff,
    HardDrop,
    RotateCW,
    RotateCCW,
    Rotate180,
    Hold,
    Pause,
    Confirm,
};

enum class ActionOutcome : std::uint8_t { Accepted, Ignored };

struct Cell {
    int x = 0;
    int y = 0;
    PieceType type = PieceType::None;
};

// Immutable-by-convention view of the game state produced by the engine.
// Coordinates: x in [0, BoardWidth), y in [0, BoardHeight) with y = 0 at the
// bottom. Visible rows are y in [0, VisibleHeight); rows above that are the
// hidden spawn buffer.
struct Snapshot {
    std::array<PieceType, BoardWidth * BoardHeight> board{};
    std::array<Cell, 4> active{};
    int activeCount = 0;
    std::array<Cell, 4> ghost{};
    int ghostCount = 0;
    PieceType hold = PieceType::None;
    bool holdUsed = false;
    std::array<PieceType, NextCount> next{};
    std::int64_t score = 0;
    int lines = 0;
    int level = 1;
    Phase phase = Phase::Start;
    int combo = 0;
    bool b2b = false;
};

} // namespace tetris
