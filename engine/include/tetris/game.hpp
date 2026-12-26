#pragma once

#include "tetris/types.hpp"

#include <chrono>
#include <cstdint>
#include <memory>

namespace tetris {

// Frontend-agnostic Tetris engine. The frontend translates keys into Actions,
// feeds elapsed time to update(), and renders snapshot().
class Game {
public:
    explicit Game(std::uint64_t seed = 0);
    ~Game();

    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    Game(Game&&) noexcept;
    Game& operator=(Game&&) noexcept;

    ActionOutcome handle(Action action);
    void update(std::chrono::nanoseconds dt);
    const Snapshot& snapshot() const noexcept;
    void reset(std::uint64_t seed);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace tetris
