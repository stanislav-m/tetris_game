#pragma once

#include "tetris/types.hpp"

#include <array>
#include <cstdint>
#include <random>

namespace tetris {

// Seeded 7-bag randomizer: every bag is a shuffled permutation of the seven
// tetrominoes.
class PieceBag {
public:
    explicit PieceBag(std::uint64_t seed = 0);
    PieceType next();
    void reset(std::uint64_t seed);

private:
    void refill();

    std::mt19937_64 rng_;
    std::array<PieceType, 7> bag_{};
    int pos_ = 7;
};

} // namespace tetris
