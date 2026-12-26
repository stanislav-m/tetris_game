#include "tetris/bag.hpp"

#include <algorithm>

namespace tetris {

PieceBag::PieceBag(std::uint64_t seed) {
    reset(seed);
}

void PieceBag::reset(std::uint64_t seed) {
    rng_.seed(seed);
    pos_ = 7;
    bag_.fill(PieceType::None);
}

void PieceBag::refill() {
    bag_ = {PieceType::I, PieceType::O, PieceType::T, PieceType::S,
            PieceType::Z, PieceType::J, PieceType::L};
    std::shuffle(bag_.begin(), bag_.end(), rng_);
    pos_ = 0;
}

PieceType PieceBag::next() {
    if (pos_ >= static_cast<int>(bag_.size())) {
        refill();
    }
    return bag_[static_cast<std::size_t>(pos_++)];
}

} // namespace tetris
