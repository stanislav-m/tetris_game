#include <catch2/catch_test_macros.hpp>

#include "tetris/rules.hpp"

#include <chrono>

using namespace std::chrono_literals;
using tetris::ClearContext;
using tetris::ClearScore;
using tetris::scoreClear;

TEST_CASE("Gravity follows the Guideline curve and caps at level 15") {
    REQUIRE(tetris::gravityInterval(1) == 1s);
    REQUIRE(tetris::gravityInterval(2) < tetris::gravityInterval(1));
    REQUIRE(tetris::gravityInterval(10) < tetris::gravityInterval(5));
    REQUIRE(tetris::gravityInterval(15) < 10ms);
    REQUIRE(tetris::gravityInterval(15) > 5ms);
    REQUIRE(tetris::gravityInterval(16) == tetris::gravityInterval(15));
    REQUIRE(tetris::gravityInterval(100) == tetris::gravityInterval(15));
    REQUIRE(tetris::gravityInterval(0) == tetris::gravityInterval(1));
}

TEST_CASE("Soft drop is 20x gravity with a one-frame floor") {
    REQUIRE(tetris::softDropInterval(1) == 50ms);
    REQUIRE(tetris::softDropInterval(15) == tetris::softDropInterval(20));
    REQUIRE(tetris::softDropInterval(15) >= std::chrono::duration_cast<std::chrono::nanoseconds>(1.0 / 60.0 * 1s));
}

TEST_CASE("Level increases every ten lines") {
    REQUIRE(tetris::levelForLines(0) == 1);
    REQUIRE(tetris::levelForLines(9) == 1);
    REQUIRE(tetris::levelForLines(10) == 2);
    REQUIRE(tetris::levelForLines(25) == 3);
}

TEST_CASE("Line clear base scores") {
    ClearContext ctx;
    ctx.level = 1;
    ctx.lines = 1;
    REQUIRE(scoreClear(ctx).total == 100 + 50); // single + first combo
    ctx.lines = 2;
    REQUIRE(scoreClear(ctx).base == 300);
    ctx.lines = 3;
    REQUIRE(scoreClear(ctx).base == 500);
    ctx.lines = 4;
    REQUIRE(scoreClear(ctx).base == 800);
    REQUIRE(scoreClear(ctx).difficult);
}

TEST_CASE("Scores scale with level") {
    ClearContext ctx;
    ctx.level = 3;
    ctx.lines = 4;
    const ClearScore sc = scoreClear(ctx);
    REQUIRE(sc.base == 2400);
    REQUIRE(sc.comboBonus == 150);
    REQUIRE(sc.total == 2550);
}

TEST_CASE("T-Spin scoring") {
    ClearContext ctx;
    ctx.tspin = true;
    ctx.level = 1;

    ctx.mini = true;
    ctx.lines = 0;
    REQUIRE(scoreClear(ctx).base == 100);
    ctx.lines = 1;
    REQUIRE(scoreClear(ctx).base == 200);
    REQUIRE(scoreClear(ctx).difficult);

    ctx.mini = false;
    ctx.lines = 0;
    REQUIRE(scoreClear(ctx).base == 400);
    REQUIRE_FALSE(scoreClear(ctx).difficult);
    ctx.lines = 1;
    REQUIRE(scoreClear(ctx).base == 800);
    ctx.lines = 2;
    REQUIRE(scoreClear(ctx).base == 1200);
    ctx.lines = 3;
    REQUIRE(scoreClear(ctx).base == 1600);
}

TEST_CASE("Back-to-back doubles difficult clears and is kept by no-line locks") {
    ClearContext ctx;
    ctx.level = 1;
    ctx.lines = 4;
    ctx.b2bActive = true;
    const ClearScore b2bTetris = scoreClear(ctx);
    REQUIRE(b2bTetris.base == 1200);
    REQUIRE(b2bTetris.b2bActive);

    // A T-Spin double with B2B: 1200 * 1.5 = 1800.
    ctx.tspin = true;
    ctx.lines = 2;
    REQUIRE(scoreClear(ctx).base == 1800);

    // A single breaks B2B.
    ctx.tspin = false;
    ctx.lines = 1;
    const ClearScore single = scoreClear(ctx);
    REQUIRE(single.base == 100);
    REQUIRE_FALSE(single.b2bActive);

    // A lock without a line clear keeps B2B alive.
    ctx.lines = 0;
    ctx.b2bActive = true;
    const ClearScore noLine = scoreClear(ctx);
    REQUIRE(noLine.total == 0);
    REQUIRE(noLine.b2bActive);
}

TEST_CASE("Combo bonus grows with consecutive clears and resets on a dry lock") {
    ClearContext ctx;
    ctx.level = 1;
    ctx.lines = 1;
    ctx.comboBefore = 0;
    REQUIRE(scoreClear(ctx).comboBonus == 50);
    REQUIRE(scoreClear(ctx).comboAfter == 1);

    ctx.comboBefore = 2;
    REQUIRE(scoreClear(ctx).comboBonus == 150);
    REQUIRE(scoreClear(ctx).comboAfter == 3);

    ctx.lines = 0;
    ctx.comboBefore = 4;
    REQUIRE(scoreClear(ctx).comboAfter == 0);
    REQUIRE(scoreClear(ctx).comboBonus == 0);
}

TEST_CASE("Perfect clear bonuses") {
    ClearContext ctx;
    ctx.level = 1;
    ctx.perfectClear = true;
    ctx.lines = 1;
    REQUIRE(scoreClear(ctx).perfectClearBonus == 800);
    ctx.lines = 2;
    REQUIRE(scoreClear(ctx).perfectClearBonus == 1200);
    ctx.lines = 3;
    REQUIRE(scoreClear(ctx).perfectClearBonus == 1800);
    ctx.lines = 4;
    REQUIRE(scoreClear(ctx).perfectClearBonus == 2000);
    ctx.level = 2;
    REQUIRE(scoreClear(ctx).perfectClearBonus == 4000);
    ctx.lines = 0;
    REQUIRE(scoreClear(ctx).perfectClearBonus == 0);
}
