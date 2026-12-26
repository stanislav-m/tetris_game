#include <catch2/catch_test_macros.hpp>

#include "tetris/bag.hpp"

#include <array>
#include <vector>

using tetris::PieceBag;
using tetris::PieceType;

TEST_CASE("Every bag is a permutation of the seven tetrominoes") {
    PieceBag bag(12345);
    for (int b = 0; b < 100; ++b) {
        std::array<int, 8> counts{};
        for (int i = 0; i < 7; ++i) {
            const int idx = static_cast<int>(bag.next());
            REQUIRE(idx >= 1);
            REQUIRE(idx <= 7);
            ++counts[static_cast<std::size_t>(idx)];
        }
        for (int t = 1; t <= 7; ++t) {
            REQUIRE(counts[static_cast<std::size_t>(t)] == 1);
        }
    }
}

TEST_CASE("PieceBag is deterministic for a given seed") {
    PieceBag a(42);
    PieceBag b(42);
    for (int i = 0; i < 200; ++i) {
        REQUIRE(a.next() == b.next());
    }
}

TEST_CASE("Different seeds produce different sequences") {
    PieceBag a(1);
    PieceBag b(2);
    bool differs = false;
    for (int i = 0; i < 50; ++i) {
        if (a.next() != b.next()) {
            differs = true;
            break;
        }
    }
    REQUIRE(differs);
}

TEST_CASE("reset reseeds the bag") {
    PieceBag bag(7);
    std::vector<PieceType> first;
    for (int i = 0; i < 14; ++i) {
        first.push_back(bag.next());
    }
    bag.reset(7);
    for (int i = 0; i < 14; ++i) {
        REQUIRE(bag.next() == first[static_cast<std::size_t>(i)]);
    }
}
