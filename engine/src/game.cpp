#include "tetris/game.hpp"

#include "tetris/bag.hpp"
#include "tetris/rules.hpp"

#include <algorithm>
#include <array>

namespace tetris {
namespace {

using namespace std::chrono_literals;

struct Shape {
    std::int8_t x[4];
    std::int8_t y[4];
};

// Local coordinates: x to the right, y up, rotation states 0 (spawn), 1 (R),
// 2 (180), 3 (L). Standard SRS orientations.
constexpr Shape kShapes[7][4] = {
    // I
    {
        {{0, 1, 2, 3}, {2, 2, 2, 2}},
        {{2, 2, 2, 2}, {0, 1, 2, 3}},
        {{0, 1, 2, 3}, {1, 1, 1, 1}},
        {{1, 1, 1, 1}, {0, 1, 2, 3}},
    },
    // O
    {
        {{1, 2, 1, 2}, {0, 0, 1, 1}},
        {{1, 2, 1, 2}, {0, 0, 1, 1}},
        {{1, 2, 1, 2}, {0, 0, 1, 1}},
        {{1, 2, 1, 2}, {0, 0, 1, 1}},
    },
    // T
    {
        {{1, 0, 1, 2}, {0, 1, 1, 1}},
        {{1, 1, 2, 1}, {0, 1, 1, 2}},
        {{0, 1, 2, 1}, {1, 1, 1, 2}},
        {{1, 0, 1, 1}, {0, 1, 1, 2}},
    },
    // S
    {
        {{1, 2, 0, 1}, {0, 0, 1, 1}},
        {{1, 1, 2, 2}, {0, 1, 1, 2}},
        {{1, 2, 0, 1}, {1, 1, 2, 2}},
        {{0, 0, 1, 1}, {0, 1, 1, 2}},
    },
    // Z
    {
        {{0, 1, 1, 2}, {0, 0, 1, 1}},
        {{2, 1, 2, 1}, {0, 1, 1, 2}},
        {{0, 1, 1, 2}, {1, 1, 2, 2}},
        {{1, 0, 1, 0}, {0, 1, 1, 2}},
    },
    // J
    {
        {{0, 0, 1, 2}, {0, 1, 1, 1}},
        {{1, 2, 1, 1}, {0, 0, 1, 2}},
        {{0, 1, 2, 2}, {1, 1, 1, 2}},
        {{1, 1, 0, 1}, {0, 1, 2, 2}},
    },
    // L
    {
        {{2, 0, 1, 2}, {0, 1, 1, 1}},
        {{1, 1, 1, 2}, {0, 1, 2, 2}},
        {{0, 1, 2, 0}, {1, 1, 1, 2}},
        {{0, 1, 1, 1}, {0, 0, 1, 2}},
    },
};

struct Kick {
    int dx;
    int dy;
};

// [from rotation][0 = clockwise, 1 = counter-clockwise][test index]
constexpr Kick kKicksJLSTZ[4][2][5] = {
    {{{0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2}},
     {{0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2}}},
    {{{0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2}},
     {{0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2}}},
    {{{0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2}},
     {{0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2}}},
    {{{0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2}},
     {{0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2}}},
};

constexpr Kick kKicksI[4][2][5] = {
    {{{0, 0}, {-2, 0}, {1, 0}, {-2, -1}, {1, 2}},
     {{0, 0}, {-1, 0}, {2, 0}, {-1, 2}, {2, -1}}},
    {{{0, 0}, {-1, 0}, {2, 0}, {-1, 2}, {2, -1}},
     {{0, 0}, {2, 0}, {-1, 0}, {2, 1}, {-1, -2}}},
    {{{0, 0}, {1, 0}, {-2, 0}, {1, -2}, {-2, 1}},
     {{0, 0}, {2, 0}, {-1, 0}, {2, 1}, {-1, -2}}},
    {{{0, 0}, {2, 0}, {-1, 0}, {2, 1}, {-1, -2}},
     {{0, 0}, {1, 0}, {-2, 0}, {1, -2}, {-2, 1}}},
};

constexpr Kick kKicks180[7] = {
    {0, 0}, {0, 1}, {1, 0}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1},
};

constexpr int kSpawnX = 3;
constexpr int kSpawnY = HiddenHeight; // spawns in the hidden buffer, just above the visible field

const Shape& shapeOf(PieceType type, int rot) {
    return kShapes[static_cast<int>(type) - 1][rot];
}

struct Piece {
    PieceType type = PieceType::None;
    int rot = 0;
    int x = 0;
    int y = 0;
};

bool isGameplayAction(Action a) {
    switch (a) {
    case Action::MoveLeft:
    case Action::MoveRight:
    case Action::SoftDropOn:
    case Action::HardDrop:
    case Action::RotateCW:
    case Action::RotateCCW:
    case Action::Rotate180:
    case Action::Hold:
        return true;
    default:
        return false;
    }
}

} // namespace

struct Game::Impl {
    Snapshot snap;
    PieceBag bag;
    Piece cur;
    std::array<PieceType, NextCount> next{};
    PieceType hold = PieceType::None;
    bool holdUsed = false;

    std::chrono::nanoseconds gravityTimer{0};
    std::chrono::nanoseconds lockTimer{0};
    std::chrono::nanoseconds dasTimer{0};
    std::chrono::nanoseconds arrTimer{0};

    bool leftHeld = false;
    bool rightHeld = false;
    int activeDir = 0; // -1 left, +1 right, 0 none
    bool softDrop = false;

    int lockResets = 0;
    int lowestY = 0;
    bool tSpinCandidate = false;
    int lastKick = 0;

    bool occupied(int x, int y) const {
        if (x < 0 || x >= BoardWidth || y < 0 || y >= BoardHeight) {
            return true;
        }
        return snap.board[static_cast<std::size_t>(y * BoardWidth + x)] != PieceType::None;
    }

    bool fits(PieceType type, int rot, int px, int py) const {
        const Shape& sh = shapeOf(type, rot);
        for (int i = 0; i < 4; ++i) {
            if (occupied(px + sh.x[i], py + sh.y[i])) {
                return false;
            }
        }
        return true;
    }

    bool canFall() const {
        return cur.type != PieceType::None && fits(cur.type, cur.rot, cur.x, cur.y - 1);
    }

    void refresh() {
        snap.activeCount = 0;
        snap.ghostCount = 0;
        snap.hold = hold;
        snap.holdUsed = holdUsed;
        snap.next = next;

        if (cur.type == PieceType::None ||
            (snap.phase != Phase::Playing && snap.phase != Phase::Paused)) {
            return;
        }

        const Shape& sh = shapeOf(cur.type, cur.rot);
        for (int i = 0; i < 4; ++i) {
            snap.active[static_cast<std::size_t>(i)] = {cur.x + sh.x[i], cur.y + sh.y[i], cur.type};
        }
        snap.activeCount = 4;

        int ghostY = cur.y;
        while (fits(cur.type, cur.rot, cur.x, ghostY - 1)) {
            --ghostY;
        }
        for (int i = 0; i < 4; ++i) {
            snap.ghost[static_cast<std::size_t>(i)] = {cur.x + sh.x[i], ghostY + sh.y[i], cur.type};
        }
        snap.ghostCount = 4;
    }

    void spawnPiece(PieceType type) {
        cur = {type, 0, kSpawnX, kSpawnY};
        gravityTimer = 0ns;
        lockTimer = 0ns;
        lockResets = 0;
        lowestY = kSpawnY;
        tSpinCandidate = false;
        lastKick = 0;
        if (!fits(type, 0, kSpawnX, kSpawnY)) {
            cur.type = PieceType::None;
            snap.phase = Phase::GameOver;
        }
    }

    void spawnFromNext() {
        const PieceType type = next[0];
        for (int i = 0; i < NextCount - 1; ++i) {
            next[static_cast<std::size_t>(i)] = next[static_cast<std::size_t>(i + 1)];
        }
        next[NextCount - 1] = bag.next();
        spawnPiece(type);
    }

    void startGame() {
        snap.phase = Phase::Playing;
        spawnFromNext();
    }

    void resetState(std::uint64_t seed) {
        bag.reset(seed);
        snap = Snapshot{};
        for (int i = 0; i < NextCount; ++i) {
            next[static_cast<std::size_t>(i)] = bag.next();
        }
        hold = PieceType::None;
        holdUsed = false;
        cur = Piece{};
        gravityTimer = lockTimer = dasTimer = arrTimer = 0ns;
        leftHeld = rightHeld = false;
        activeDir = 0;
        softDrop = false;
        lockResets = 0;
        lowestY = 0;
        tSpinCandidate = false;
        lastKick = 0;
        snap.phase = Phase::Start;
        snap.level = 1;
        refresh();
    }

    void onGroundedMove() {
        if (!canFall()) {
            if (lockResets < MaxLockResets) {
                lockTimer = 0ns;
                ++lockResets;
            }
        } else {
            lockTimer = 0ns;
        }
    }

    bool tryMove(int dx, int dy) {
        if (cur.type == PieceType::None || !fits(cur.type, cur.rot, cur.x + dx, cur.y + dy)) {
            return false;
        }
        cur.x += dx;
        cur.y += dy;

        if (dx != 0) {
            tSpinCandidate = false;
        }
        if (dy != 0) {
            tSpinCandidate = false;
            if (cur.y < lowestY) {
                lowestY = cur.y;
                lockResets = 0;
            }
        }

        if (!canFall()) {
            if (dx != 0 || dy > 0) {
                if (lockResets < MaxLockResets) {
                    lockTimer = 0ns;
                    ++lockResets;
                }
            } else {
                lockTimer = 0ns;
            }
        } else {
            lockTimer = 0ns;
        }
        return true;
    }

    ActionOutcome rotate(int dir) {
        if (cur.type == PieceType::None || cur.type == PieceType::O) {
            return ActionOutcome::Ignored;
        }
        const int from = cur.rot;
        const int to = (dir == 2) ? (from + 2) % 4 : (from + dir + 4) % 4;

        const Kick* kicks = nullptr;
        int count = 0;
        if (dir == 2) {
            kicks = kKicks180;
            count = 7;
        } else {
            const int idx = (dir == 1) ? 0 : 1;
            kicks = (cur.type == PieceType::I) ? kKicksI[from][idx] : kKicksJLSTZ[from][idx];
            count = 5;
        }

        for (int i = 0; i < count; ++i) {
            const int nx = cur.x + kicks[i].dx;
            const int ny = cur.y + kicks[i].dy;
            if (fits(cur.type, to, nx, ny)) {
                cur.rot = to;
                cur.x = nx;
                cur.y = ny;
                lastKick = i;
                tSpinCandidate = (cur.type == PieceType::T);
                onGroundedMove();
                return ActionOutcome::Accepted;
            }
        }
        return ActionOutcome::Ignored;
    }

    ActionOutcome doHold() {
        if (holdUsed || cur.type == PieceType::None) {
            return ActionOutcome::Ignored;
        }
        const PieceType current = cur.type;
        if (hold == PieceType::None) {
            hold = current;
            spawnFromNext();
        } else {
            const PieceType swapped = hold;
            hold = current;
            spawnPiece(swapped);
        }
        holdUsed = true;
        return ActionOutcome::Accepted;
    }

    void lockPiece() {
        const Shape& sh = shapeOf(cur.type, cur.rot);
        bool allAboveVisible = true;
        for (int i = 0; i < 4; ++i) {
            const int x = cur.x + sh.x[i];
            const int y = cur.y + sh.y[i];
            if (y < BoardHeight && y >= 0 && x >= 0 && x < BoardWidth) {
                snap.board[static_cast<std::size_t>(y * BoardWidth + x)] = cur.type;
            }
            if (y < HiddenHeight) {
                allAboveVisible = false;
            }
        }

        // T-Spin detection: three or more corners around the T center occupied.
        bool tspin = false;
        bool mini = false;
        if (cur.type == PieceType::T && tSpinCandidate) {
            const int cx = cur.x + 1;
            const int cy = cur.y + 1;
            const bool tl = occupied(cx - 1, cy + 1);
            const bool tr = occupied(cx + 1, cy + 1);
            const bool bl = occupied(cx - 1, cy - 1);
            const bool br = occupied(cx + 1, cy - 1);
            const int corners = static_cast<int>(tl) + static_cast<int>(tr) + static_cast<int>(bl) + static_cast<int>(br);
            if (corners >= 3) {
                tspin = true;
                bool frontA = false;
                bool frontB = false;
                switch (cur.rot) {
                case 0: frontA = tl; frontB = tr; break;
                case 1: frontA = tr; frontB = br; break;
                case 2: frontA = bl; frontB = br; break;
                default: frontA = tl; frontB = bl; break;
                }
                mini = !(frontA && frontB) && lastKick != 4;
            }
        }

        // Clear full rows.
        int cleared = 0;
        for (int y = 0; y < BoardHeight;) {
            bool full = true;
            for (int x = 0; x < BoardWidth; ++x) {
                if (snap.board[static_cast<std::size_t>(y * BoardWidth + x)] == PieceType::None) {
                    full = false;
                    break;
                }
            }
            if (!full) {
                ++y;
                continue;
            }
            ++cleared;
            for (int yy = y; yy < BoardHeight - 1; ++yy) {
                for (int x = 0; x < BoardWidth; ++x) {
                    snap.board[static_cast<std::size_t>(yy * BoardWidth + x)] =
                        snap.board[static_cast<std::size_t>((yy + 1) * BoardWidth + x)];
                }
            }
            for (int x = 0; x < BoardWidth; ++x) {
                snap.board[static_cast<std::size_t>((BoardHeight - 1) * BoardWidth + x)] = PieceType::None;
            }
        }

        bool perfectClear = cleared > 0;
        if (perfectClear) {
            for (const PieceType c : snap.board) {
                if (c != PieceType::None) {
                    perfectClear = false;
                    break;
                }
            }
        }

        ClearContext ctx;
        ctx.tspin = tspin;
        ctx.mini = mini && cleared <= 1;
        ctx.lines = cleared;
        ctx.b2bActive = snap.b2b;
        ctx.comboBefore = snap.combo;
        ctx.level = snap.level;
        ctx.perfectClear = perfectClear;

        const ClearScore sc = scoreClear(ctx);
        snap.score += sc.total;
        snap.combo = sc.comboAfter;
        snap.b2b = sc.b2bActive;
        snap.lines += cleared;
        snap.level = levelForLines(snap.lines);

        if (allAboveVisible) {
            cur.type = PieceType::None;
            snap.phase = Phase::GameOver;
            return;
        }
        holdUsed = false;
        spawnFromNext();
    }

    ActionOutcome applyAction(Action a) {
        switch (a) {
        case Action::MoveLeft: {
            leftHeld = true;
            activeDir = -1;
            dasTimer = 0ns;
            arrTimer = 0ns;
            tryMove(-1, 0);
            return ActionOutcome::Accepted;
        }
        case Action::MoveRight: {
            rightHeld = true;
            activeDir = 1;
            dasTimer = 0ns;
            arrTimer = 0ns;
            tryMove(1, 0);
            return ActionOutcome::Accepted;
        }
        case Action::MoveLeftRelease: {
            if (!leftHeld) {
                return ActionOutcome::Ignored;
            }
            leftHeld = false;
            if (activeDir == -1) {
                activeDir = rightHeld ? 1 : 0;
                dasTimer = 0ns;
                arrTimer = 0ns;
            }
            return ActionOutcome::Accepted;
        }
        case Action::MoveRightRelease: {
            if (!rightHeld) {
                return ActionOutcome::Ignored;
            }
            rightHeld = false;
            if (activeDir == 1) {
                activeDir = leftHeld ? -1 : 0;
                dasTimer = 0ns;
                arrTimer = 0ns;
            }
            return ActionOutcome::Accepted;
        }
        case Action::SoftDropOn: {
            softDrop = true;
            gravityTimer = 0ns;
            return ActionOutcome::Accepted;
        }
        case Action::SoftDropOff: {
            if (!softDrop) {
                return ActionOutcome::Ignored;
            }
            softDrop = false;
            gravityTimer = 0ns;
            return ActionOutcome::Accepted;
        }
        case Action::HardDrop: {
            int cells = 0;
            while (fits(cur.type, cur.rot, cur.x, cur.y - 1)) {
                --cur.y;
                ++cells;
            }
            snap.score += 2 * cells;
            lockPiece();
            return ActionOutcome::Accepted;
        }
        case Action::RotateCW:
            return rotate(1);
        case Action::RotateCCW:
            return rotate(-1);
        case Action::Rotate180:
            return rotate(2);
        case Action::Hold:
            return doHold();
        default:
            return ActionOutcome::Ignored;
        }
    }
};

Game::Game(std::uint64_t seed) : impl_(std::make_unique<Impl>()) {
    impl_->resetState(seed);
}

Game::~Game() = default;
Game::Game(Game&&) noexcept = default;
Game& Game::operator=(Game&&) noexcept = default;

ActionOutcome Game::handle(Action action) {
    Impl& s = *impl_;

    if (action == Action::Pause) {
        if (s.snap.phase == Phase::Playing) {
            s.snap.phase = Phase::Paused;
            s.refresh();
            return ActionOutcome::Accepted;
        }
        if (s.snap.phase == Phase::Paused) {
            s.snap.phase = Phase::Playing;
            s.refresh();
            return ActionOutcome::Accepted;
        }
        return ActionOutcome::Ignored;
    }

    if (s.snap.phase == Phase::Start) {
        if (action == Action::Confirm) {
            s.startGame();
            s.refresh();
            return ActionOutcome::Accepted;
        }
        if (!isGameplayAction(action)) {
            return ActionOutcome::Ignored;
        }
        s.startGame();
        if (s.snap.phase != Phase::Playing) {
            s.refresh();
            return ActionOutcome::Accepted;
        }
    } else if (s.snap.phase == Phase::Paused) {
        if (action == Action::Confirm) {
            s.snap.phase = Phase::Playing;
            s.refresh();
            return ActionOutcome::Accepted;
        }
        return ActionOutcome::Ignored;
    } else if (s.snap.phase == Phase::GameOver) {
        return ActionOutcome::Ignored;
    }

    const ActionOutcome outcome = s.applyAction(action);
    s.refresh();
    return outcome;
}

void Game::update(std::chrono::nanoseconds dt) {
    Impl& s = *impl_;
    if (s.snap.phase != Phase::Playing || dt <= 0ns) {
        return;
    }
    if (dt > 1s) {
        dt = 1s;
    }

    // DAS / ARR auto-repeat for horizontal movement.
    if (s.activeDir != 0) {
        s.dasTimer += dt;
        if (s.dasTimer >= DasDelay) {
            s.arrTimer += s.dasTimer - DasDelay;
            s.dasTimer = DasDelay;
            while (s.arrTimer >= ArrInterval) {
                s.arrTimer -= ArrInterval;
                if (!s.tryMove(s.activeDir, 0)) {
                    s.arrTimer = 0ns;
                    break;
                }
            }
        }
    }

    // Gravity / soft drop.
    const auto interval = s.softDrop ? softDropInterval(s.snap.level) : gravityInterval(s.snap.level);
    s.gravityTimer += dt;
    while (s.gravityTimer >= interval) {
        s.gravityTimer -= interval;
        if (s.fits(s.cur.type, s.cur.rot, s.cur.x, s.cur.y - 1)) {
            --s.cur.y;
            if (s.cur.y < s.lowestY) {
                s.lowestY = s.cur.y;
                s.lockResets = 0;
            }
            s.lockTimer = 0ns;
            if (s.softDrop) {
                s.tSpinCandidate = false;
                s.snap.score += 1;
            }
        } else {
            s.gravityTimer = 0ns;
            break;
        }
    }

    // Lock delay.
    if (!s.canFall()) {
        s.lockTimer += dt;
        if (s.lockTimer >= LockDelay) {
            s.lockPiece();
        }
    } else {
        s.lockTimer = 0ns;
    }

    s.refresh();
}

const Snapshot& Game::snapshot() const noexcept {
    return impl_->snap;
}

void Game::reset(std::uint64_t seed) {
    impl_->resetState(seed);
}

} // namespace tetris
