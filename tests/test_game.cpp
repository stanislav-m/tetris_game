#include <catch2/catch_test_macros.hpp>

#include "tetris/bag.hpp"
#include "tetris/game.hpp"
#include "tetris/rules.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <initializer_list>

using namespace std::chrono_literals;
using tetris::Action;
using tetris::ActionOutcome;
using tetris::Game;
using tetris::Phase;
using tetris::PieceBag;
using tetris::PieceType;
using tetris::Snapshot;

namespace {

constexpr auto kFrame = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::duration<double>(1.0 / 60.0));

void runFor(Game& game, std::chrono::nanoseconds total) {
    while (total > 0ns) {
        const auto step = std::min(total, kFrame);
        game.update(step);
        total -= step;
    }
}

void tap(Game& game, Action press, Action release) {
    game.handle(press);
    game.handle(release);
}

std::uint64_t findSeed(std::initializer_list<PieceType> prefix) {
    for (std::uint64_t seed = 0; seed < 2000000; ++seed) {
        PieceBag bag(seed);
        bool ok = true;
        for (const PieceType t : prefix) {
            if (bag.next() != t) {
                ok = false;
                break;
            }
        }
        if (ok) {
            return seed;
        }
    }
    FAIL("no seed found for requested piece prefix");
    return 0;
}

PieceType activeType(const Game& game) {
    const Snapshot& s = game.snapshot();
    return s.activeCount > 0 ? s.active[0].type : PieceType::None;
}

bool atGhost(const Game& game) {
    const Snapshot& s = game.snapshot();
    if (s.activeCount != 4 || s.ghostCount != 4) {
        return false;
    }
    for (int i = 0; i < 4; ++i) {
        if (s.active[static_cast<std::size_t>(i)].y != s.ghost[static_cast<std::size_t>(i)].y) {
            return false;
        }
    }
    return true;
}

// Soft-drops until the active piece sits on the ghost position, then releases
// soft drop. Lock delay has barely started when this returns.
void dropToGround(Game& game) {
    game.handle(Action::SoftDropOn);
    for (int i = 0; i < 600; ++i) {
        if (atGhost(game)) {
            break;
        }
        game.update(kFrame);
    }
    game.handle(Action::SoftDropOff);
}

} // namespace

TEST_CASE("A new game starts in the Start phase with a full preview queue") {
    Game game(1);
    const Snapshot& s = game.snapshot();
    REQUIRE(s.phase == Phase::Start);
    REQUIRE(s.activeCount == 0);
    REQUIRE(s.ghostCount == 0);
    REQUIRE(s.score == 0);
    REQUIRE(s.lines == 0);
    REQUIRE(s.level == 1);
    REQUIRE(s.hold == PieceType::None);
    for (const PieceType t : s.next) {
        REQUIRE(t != PieceType::None);
    }
    for (const PieceType c : s.board) {
        REQUIRE(c == PieceType::None);
    }
}

TEST_CASE("Confirm starts the game and spawns the first queued piece") {
    Game game(1);
    const PieceType first = game.snapshot().next[0];
    REQUIRE(game.handle(Action::Confirm) == ActionOutcome::Accepted);
    const Snapshot& s = game.snapshot();
    REQUIRE(s.phase == Phase::Playing);
    REQUIRE(s.activeCount == 4);
    REQUIRE(s.ghostCount == 4);
    REQUIRE(activeType(game) == first);
}

TEST_CASE("A movement action in Start phase starts the game and applies the move") {
    Game game(findSeed({PieceType::O}));
    REQUIRE(game.handle(Action::MoveLeft) == ActionOutcome::Accepted);
    const Snapshot& s = game.snapshot();
    REQUIRE(s.phase == Phase::Playing);
    REQUIRE(s.activeCount == 4);
    int minX = 100;
    for (int i = 0; i < 4; ++i) {
        minX = std::min(minX, s.active[static_cast<std::size_t>(i)].x);
    }
    REQUIRE(minX == 3); // O spawns at columns 4-5 and moved one cell left
    game.handle(Action::MoveLeftRelease);
}

TEST_CASE("Gravity drops the piece one cell per second at level 1") {
    Game game(1);
    game.handle(Action::Confirm);
    const int startY = game.snapshot().active[0].y;
    runFor(game, 900ms);
    REQUIRE(game.snapshot().active[0].y == startY);
    runFor(game, 200ms);
    REQUIRE(game.snapshot().active[0].y == startY - 1);
}

TEST_CASE("Soft drop moves faster and awards one point per cell") {
    Game game(1);
    game.handle(Action::Confirm);
    const int startY = game.snapshot().active[0].y;
    game.handle(Action::SoftDropOn);
    runFor(game, 1100ms);
    const Snapshot& s = game.snapshot();
    REQUIRE(s.score == startY); // one point per soft-dropped cell
    REQUIRE(atGhost(game));
    REQUIRE(s.phase == Phase::Playing); // lock delay has not elapsed yet
    game.handle(Action::SoftDropOff);
}

TEST_CASE("Hard drop locks the piece, awards two points per cell, and spawns the next piece") {
    Game game(1);
    game.handle(Action::Confirm);
    const Snapshot before = game.snapshot();
    const int startY = before.active[0].y;
    const PieceType expectedNext = before.next[0];
    REQUIRE(game.handle(Action::HardDrop) == ActionOutcome::Accepted);
    const Snapshot& s = game.snapshot();
    REQUIRE(s.score == 2 * startY);
    REQUIRE(activeType(game) == expectedNext);
    REQUIRE(s.phase == Phase::Playing);
    int locked = 0;
    for (const PieceType c : s.board) {
        if (c != PieceType::None) {
            ++locked;
        }
    }
    REQUIRE(locked == 4);
}

TEST_CASE("Lock delay locks a grounded piece after 500 ms") {
    Game game(1);
    game.handle(Action::Confirm);
    dropToGround(game);
    const PieceType grounded = activeType(game);
    const PieceType expectedNext = game.snapshot().next[0];

    runFor(game, 400ms);
    REQUIRE(activeType(game) == grounded);
    REQUIRE(game.snapshot().activeCount == 4);

    runFor(game, 200ms);
    REQUIRE(activeType(game) == expectedNext);
}

TEST_CASE("Lock delay resets on move at most 15 times") {
    Game game(1);
    game.handle(Action::Confirm);
    dropToGround(game);
    const PieceType grounded = activeType(game);

    for (int i = 0; i < tetris::MaxLockResets; ++i) {
        runFor(game, 400ms);
        if (i % 2 == 0) {
            tap(game, Action::MoveLeft, Action::MoveLeftRelease);
        } else {
            tap(game, Action::MoveRight, Action::MoveRightRelease);
        }
        REQUIRE(activeType(game) == grounded);
    }

    // The 16th move no longer resets the timer, so the piece locks.
    runFor(game, 400ms);
    tap(game, Action::MoveLeft, Action::MoveLeftRelease);
    runFor(game, 200ms);
    REQUIRE(activeType(game) != grounded);
}

TEST_CASE("I piece kicks off the left wall when rotating") {
    Game game(findSeed({PieceType::I}));
    game.handle(Action::Confirm);
    REQUIRE(game.handle(Action::RotateCW) == ActionOutcome::Accepted); // vertical
    for (int i = 0; i < 10; ++i) {
        tap(game, Action::MoveLeft, Action::MoveLeftRelease);
    }
    REQUIRE(game.handle(Action::RotateCW) == ActionOutcome::Accepted); // horizontal again, kicked right
    const Snapshot& s = game.snapshot();
    REQUIRE(s.activeCount == 4);
    int minX = 100;
    int maxX = -100;
    int minY = 100;
    int maxY = -100;
    for (int i = 0; i < 4; ++i) {
        minX = std::min(minX, s.active[static_cast<std::size_t>(i)].x);
        maxX = std::max(maxX, s.active[static_cast<std::size_t>(i)].x);
        minY = std::min(minY, s.active[static_cast<std::size_t>(i)].y);
        maxY = std::max(maxY, s.active[static_cast<std::size_t>(i)].y);
    }
    REQUIRE(minX == 0);
    REQUIRE(maxX == 3);
    REQUIRE(minY == maxY);
}

TEST_CASE("Hold swaps pieces once per drop") {
    Game game(1);
    game.handle(Action::Confirm);
    const PieceType first = activeType(game);
    const PieceType second = game.snapshot().next[0];
    const PieceType third = game.snapshot().next[1];

    REQUIRE(game.handle(Action::Hold) == ActionOutcome::Accepted);
    REQUIRE(game.snapshot().hold == first);
    REQUIRE(game.snapshot().holdUsed);
    REQUIRE(activeType(game) == second);

    // Holding again before locking is ignored.
    REQUIRE(game.handle(Action::Hold) == ActionOutcome::Ignored);
    REQUIRE(activeType(game) == second);

    game.handle(Action::HardDrop);
    REQUIRE(activeType(game) == third);
    REQUIRE_FALSE(game.snapshot().holdUsed);

    REQUIRE(game.handle(Action::Hold) == ActionOutcome::Accepted);
    REQUIRE(activeType(game) == first);
    REQUIRE(game.snapshot().hold == third);
}

TEST_CASE("Holding a direction auto-repeats via DAS/ARR and release stops it") {
    Game game(findSeed({PieceType::O}));
    game.handle(Action::Confirm);
    game.handle(Action::MoveLeft); // press without release
    runFor(game, 1000ms);
    int minX = 100;
    for (int i = 0; i < 4; ++i) {
        minX = std::min(minX, game.snapshot().active[static_cast<std::size_t>(i)].x);
    }
    REQUIRE(minX == 0); // auto-repeated all the way to the left wall

    game.handle(Action::MoveLeftRelease);
    tap(game, Action::MoveRight, Action::MoveRightRelease);
    runFor(game, 1000ms);
    minX = 100;
    for (int i = 0; i < 4; ++i) {
        minX = std::min(minX, game.snapshot().active[static_cast<std::size_t>(i)].x);
    }
    REQUIRE(minX == 1); // no further auto-repeat after release
}

TEST_CASE("Pause freezes the game until resumed") {
    Game game(1);
    game.handle(Action::Confirm);
    const int y = game.snapshot().active[0].y;

    REQUIRE(game.handle(Action::Pause) == ActionOutcome::Accepted);
    REQUIRE(game.snapshot().phase == Phase::Paused);
    runFor(game, 2s);
    REQUIRE(game.snapshot().active[0].y == y);
    REQUIRE(game.handle(Action::MoveLeft) == ActionOutcome::Ignored);

    REQUIRE(game.handle(Action::Pause) == ActionOutcome::Accepted);
    REQUIRE(game.snapshot().phase == Phase::Playing);
    runFor(game, 1100ms);
    REQUIRE(game.snapshot().active[0].y == y - 1);
}

TEST_CASE("I, O, L, Z clear a single line and score it") {
    // First bag order: I, O, L, Z.
    Game game(findSeed({PieceType::I, PieceType::O, PieceType::L, PieceType::Z}));
    game.handle(Action::Confirm);

    // I horizontal at columns 0-3.
    for (int i = 0; i < 3; ++i) {
        tap(game, Action::MoveLeft, Action::MoveLeftRelease);
    }
    game.handle(Action::HardDrop);

    // O at columns 4-5.
    game.handle(Action::HardDrop);

    // L rotated CCW (vertical foot at columns 8-9).
    REQUIRE(game.handle(Action::RotateCCW) == ActionOutcome::Accepted);
    for (int i = 0; i < 5; ++i) {
        tap(game, Action::MoveRight, Action::MoveRightRelease);
    }
    game.handle(Action::HardDrop);

    // Z at columns 6-7 completes the bottom row.
    for (int i = 0; i < 3; ++i) {
        tap(game, Action::MoveRight, Action::MoveRightRelease);
    }
    game.handle(Action::HardDrop);

    const Snapshot& s = game.snapshot();
    REQUIRE(s.lines == 1);
    REQUIRE(s.combo == 1);
    REQUIRE_FALSE(s.b2b);
    // Hard drops: I 22 cells, O 20, L 20, Z 20 -> 82 cells * 2 = 164.
    // Single 100 + first combo 50 = 150. Total 314.
    REQUIRE(s.score == 164 + 100 + 50);
    int remaining = 0;
    for (const PieceType c : s.board) {
        if (c != PieceType::None) {
            ++remaining;
        }
    }
    REQUIRE(remaining == 6); // O (2) + Z (2) + L (2) leftovers shifted down

    // The next piece locks without clearing: combo resets.
    game.handle(Action::HardDrop);
    REQUIRE(game.snapshot().combo == 0);
    REQUIRE(game.snapshot().lines == 1);
}

TEST_CASE("Stacking in one column eventually tops the game out") {
    Game game(1);
    game.handle(Action::Confirm);
    for (int piece = 0; piece < 60 && game.snapshot().phase == Phase::Playing; ++piece) {
        for (int i = 0; i < 10; ++i) {
            tap(game, Action::MoveLeft, Action::MoveLeftRelease);
        }
        game.handle(Action::HardDrop);
    }
    REQUIRE(game.snapshot().phase == Phase::GameOver);
    REQUIRE(game.handle(Action::HardDrop) == ActionOutcome::Ignored);
    REQUIRE(game.handle(Action::Confirm) == ActionOutcome::Ignored);
}

TEST_CASE("Reset returns the game to Start with a fresh seed") {
    Game game(1);
    game.handle(Action::Confirm);
    game.handle(Action::HardDrop);
    REQUIRE(game.snapshot().score > 0);

    game.reset(99);
    const Snapshot& s = game.snapshot();
    REQUIRE(s.phase == Phase::Start);
    REQUIRE(s.score == 0);
    REQUIRE(s.lines == 0);
    REQUIRE(s.level == 1);
    REQUIRE(s.activeCount == 0);
    REQUIRE(s.hold == PieceType::None);
    for (const PieceType c : s.board) {
        REQUIRE(c == PieceType::None);
    }
}
