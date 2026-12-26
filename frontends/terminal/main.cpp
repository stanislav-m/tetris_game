#include "tetris/game.hpp"

#include <ncurses.h>

#include <algorithm>
#include <chrono>
#include <clocale>
#include <cstdint>
#include <random>
#include <string>
#include <thread>

namespace {

using tetris::Action;
using tetris::PieceType;
using tetris::Snapshot;

constexpr int kMinCols = 64;
constexpr int kMinLines = 24;
constexpr int kBoardTop = 2;
constexpr int kBoardLeft = 2;
constexpr int kPanelLeft = 26;
constexpr int kSoftDropHoldMs = 150;

short pieceColor(PieceType type) {
    switch (type) {
    case PieceType::I: return COLOR_CYAN;
    case PieceType::O: return COLOR_YELLOW;
    case PieceType::T: return COLOR_MAGENTA;
    case PieceType::S: return COLOR_GREEN;
    case PieceType::Z: return COLOR_RED;
    case PieceType::J: return COLOR_BLUE;
    case PieceType::L: return COLOR_WHITE;
    default: return COLOR_WHITE;
    }
}

int pieceIndex(PieceType type) {
    return static_cast<int>(type); // 1..7
}

void initColors() {
    if (!has_colors()) {
        return;
    }
    start_color();
    use_default_colors();
    for (int i = 1; i <= 7; ++i) {
        const auto type = static_cast<PieceType>(i);
        const short color = pieceColor(type);
        init_pair(static_cast<short>(i), COLOR_BLACK, color);      // filled cell
        init_pair(static_cast<short>(7 + i), color, -1);           // ghost cell
    }
    init_pair(15, COLOR_WHITE, -1);
    init_pair(16, COLOR_CYAN, -1);
}

void put(int row, int col, const std::string& text, int attr = 0) {
    if (row < 0 || row >= LINES || col < 0 || col >= COLS) {
        return;
    }
    attron(attr);
    mvaddnstr(row, col, text.c_str(), std::max(0, COLS - col));
    attroff(attr);
}

void drawCell(int row, int col, PieceType type, bool ghost, bool filled) {
    if (filled) {
        attron(COLOR_PAIR(pieceIndex(type)));
        mvaddstr(row, col, "  ");
        attroff(COLOR_PAIR(pieceIndex(type)));
    } else if (ghost) {
        attron(COLOR_PAIR(7 + pieceIndex(type)));
        mvaddstr(row, col, "░░");
        attroff(COLOR_PAIR(7 + pieceIndex(type)));
    } else {
        mvaddstr(row, col, "  ");
    }
}

void drawPreview(int top, int left, PieceType type, int width) {
    if (type == PieceType::None) {
        return;
    }
    // Spawn-orientation cells, x right, y up.
    static constexpr int kCount = 4;
    int xs[7][4] = {{0, 1, 2, 3}, {0, 1, 0, 1}, {1, 0, 1, 2}, {1, 2, 0, 1}, {0, 1, 1, 2}, {0, 0, 1, 2}, {2, 0, 1, 2}};
    int ys[7][4] = {{0, 0, 0, 0}, {0, 0, 1, 1}, {0, 1, 1, 1}, {0, 0, 1, 1}, {0, 0, 1, 1}, {0, 1, 1, 1}, {0, 1, 1, 1}};
    const int idx = pieceIndex(type) - 1;
    int minX = xs[idx][0];
    int maxX = xs[idx][0];
    int minY = ys[idx][0];
    int maxY = ys[idx][0];
    for (int i = 1; i < kCount; ++i) {
        minX = std::min(minX, xs[idx][i]);
        maxX = std::max(maxX, xs[idx][i]);
        minY = std::min(minY, ys[idx][i]);
        maxY = std::max(maxY, ys[idx][i]);
    }
    const int w = (maxX - minX + 1) * 2;
    const int originCol = left + std::max(0, (width - w) / 2);
    for (int i = 0; i < kCount; ++i) {
        const int row = top + (maxY - ys[idx][i]);
        const int col = originCol + (xs[idx][i] - minX) * 2;
        drawCell(row, col, type, false, true);
    }
}

void render(const Snapshot& snap) {
    erase();

    if (COLS < kMinCols || LINES < kMinLines) {
        put(0, 0, "Terminal too small: need at least " + std::to_string(kMinCols) + "x" +
                      std::to_string(kMinLines) + " (x to quit)", A_BOLD);
        refresh();
        return;
    }

    // Board border.
    put(kBoardTop - 1, kBoardLeft - 1, "+" + std::string(tetris::BoardWidth * 2, '-') + "+", COLOR_PAIR(15));
    for (int row = 0; row < tetris::VisibleHeight; ++row) {
        put(kBoardTop + row, kBoardLeft - 1, "|", COLOR_PAIR(15));
        put(kBoardTop + row, kBoardLeft + tetris::BoardWidth * 2, "|", COLOR_PAIR(15));
    }
    put(kBoardTop + tetris::VisibleHeight, kBoardLeft - 1, "+" + std::string(tetris::BoardWidth * 2, '-') + "+", COLOR_PAIR(15));

    // Locked cells.
    for (int y = 0; y < tetris::VisibleHeight; ++y) {
        const int row = kBoardTop + (tetris::VisibleHeight - 1 - y);
        for (int x = 0; x < tetris::BoardWidth; ++x) {
            const PieceType type = snap.board[static_cast<std::size_t>(y * tetris::BoardWidth + x)];
            if (type != PieceType::None) {
                drawCell(row, kBoardLeft + x * 2, type, false, true);
            }
        }
    }

    // Ghost piece.
    for (int i = 0; i < snap.ghostCount; ++i) {
        const tetris::Cell& c = snap.ghost[static_cast<std::size_t>(i)];
        if (c.y >= 0 && c.y < tetris::VisibleHeight) {
            const int row = kBoardTop + (tetris::VisibleHeight - 1 - c.y);
            drawCell(row, kBoardLeft + c.x * 2, c.type, true, false);
        }
    }

    // Active piece.
    for (int i = 0; i < snap.activeCount; ++i) {
        const tetris::Cell& c = snap.active[static_cast<std::size_t>(i)];
        if (c.y >= 0 && c.y < tetris::VisibleHeight) {
            const int row = kBoardTop + (tetris::VisibleHeight - 1 - c.y);
            drawCell(row, kBoardLeft + c.x * 2, c.type, false, true);
        }
    }

    // Side panel.
    put(kBoardTop, kPanelLeft, "HOLD", A_BOLD | COLOR_PAIR(16));
    drawPreview(kBoardTop + 1, kPanelLeft, snap.hold, 10);

    put(kBoardTop + 4, kPanelLeft, "NEXT", A_BOLD | COLOR_PAIR(16));
    for (int i = 0; i < tetris::NextCount; ++i) {
        drawPreview(kBoardTop + 5 + i * 2, kPanelLeft, snap.next[static_cast<std::size_t>(i)], 10);
    }

    put(kBoardTop + 16, kPanelLeft, "SCORE", A_BOLD | COLOR_PAIR(16));
    put(kBoardTop + 17, kPanelLeft, std::to_string(snap.score), A_BOLD);
    put(kBoardTop + 18, kPanelLeft, "LINES " + std::to_string(snap.lines) + "  LEVEL " + std::to_string(snap.level));

    put(kBoardTop + 20, kPanelLeft, "a/d move  s soft  Space hard", COLOR_PAIR(15));
    put(kBoardTop + 21, kPanelLeft, "w/q/e rotate  c hold  p pause", COLOR_PAIR(15));
    put(kBoardTop + 22, kPanelLeft, "r restart  x quit", COLOR_PAIR(15));

    if (snap.phase == tetris::Phase::Start) {
        put(kBoardTop + 9, kBoardLeft + 6, "  TETRIS  ", A_BOLD | A_REVERSE);
        put(kBoardTop + 10, kBoardLeft + 1, "  Enter to start  ", A_REVERSE);
    } else if (snap.phase == tetris::Phase::Paused) {
        put(kBoardTop + 9, kBoardLeft + 7, " PAUSED ", A_BOLD | A_REVERSE);
        put(kBoardTop + 10, kBoardLeft + 3, " p to resume ", A_REVERSE);
    } else if (snap.phase == tetris::Phase::GameOver) {
        put(kBoardTop + 9, kBoardLeft + 5, " GAME OVER ", A_BOLD | A_REVERSE);
        put(kBoardTop + 10, kBoardLeft + 4, " r to restart ", A_REVERSE);
    }

    refresh();
}

} // namespace

int main() {
    std::setlocale(LC_ALL, "");
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    nodelay(stdscr, TRUE);
    initColors();

    std::random_device rd;
    auto freshSeed = [&rd]() -> std::uint64_t {
        return (static_cast<std::uint64_t>(rd()) << 32) ^ static_cast<std::uint64_t>(rd());
    };

    tetris::Game game(freshSeed());
    auto last = std::chrono::steady_clock::now();
    auto softDropDeadline = std::chrono::steady_clock::time_point{};
    bool softDropActive = false;

    bool running = true;
    while (running) {
        int ch = getch();
        while (ch != ERR) {
            const auto now = std::chrono::steady_clock::now();
            switch (ch) {
            case 'q':
            case 'Q':
                game.handle(Action::RotateCCW);
                break;
            case 'x':
            case 'X':
                running = false;
                break;
            case 'a':
            case 'A':
            case KEY_LEFT:
                game.handle(Action::MoveLeft);
                game.handle(Action::MoveLeftRelease);
                break;
            case 'd':
            case 'D':
            case KEY_RIGHT:
                game.handle(Action::MoveRight);
                game.handle(Action::MoveRightRelease);
                break;
            case 's':
            case 'S':
            case KEY_DOWN:
                if (!softDropActive) {
                    game.handle(Action::SoftDropOn);
                    softDropActive = true;
                }
                softDropDeadline = now + std::chrono::milliseconds(kSoftDropHoldMs);
                break;
            case ' ':
                game.handle(Action::HardDrop);
                break;
            case 'w':
            case 'W':
            case KEY_UP:
                game.handle(Action::RotateCW);
                break;
            case 'e':
            case 'E':
                game.handle(Action::Rotate180);
                break;
            case 'c':
            case 'C':
                game.handle(Action::Hold);
                break;
            case 'p':
            case 'P':
                game.handle(Action::Pause);
                break;
            case 'r':
            case 'R':
                game.reset(freshSeed());
                softDropActive = false;
                break;
            case '\n':
            case '\r':
            case KEY_ENTER:
                game.handle(Action::Confirm);
                break;
            case KEY_RESIZE:
                break;
            default:
                break;
            }
            ch = getch();
        }

        const auto now = std::chrono::steady_clock::now();
        if (softDropActive && now >= softDropDeadline) {
            game.handle(Action::SoftDropOff);
            softDropActive = false;
        }

        auto dt = std::chrono::duration_cast<std::chrono::nanoseconds>(now - last);
        last = now;
        if (dt > std::chrono::milliseconds(100)) {
            dt = std::chrono::milliseconds(100);
        }
        game.update(dt);
        render(game.snapshot());
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

    endwin();
    return 0;
}
