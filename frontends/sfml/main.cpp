#include "tetris/game.hpp"

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <random>
#include <string>

namespace {

using tetris::Action;
using tetris::PieceType;
using tetris::Snapshot;

constexpr int kCell = 32;
constexpr int kBoardX = 32;
constexpr int kBoardY = 48;
constexpr int kWindowW = 620;
constexpr int kWindowH = 720;
constexpr int kPanelX = 384;

const sf::Color kBackground{16, 18, 24};
const sf::Color kBoardColor{24, 27, 36};
const sf::Color kGridColor{38, 42, 56};
const sf::Color kTextColor{226, 232, 240};
const sf::Color kMutedColor{148, 163, 184};

sf::Color pieceColor(PieceType type) {
    switch (type) {
    case PieceType::I: return {34, 211, 238};
    case PieceType::O: return {250, 204, 21};
    case PieceType::T: return {168, 85, 247};
    case PieceType::S: return {74, 222, 128};
    case PieceType::Z: return {248, 113, 113};
    case PieceType::J: return {96, 165, 250};
    case PieceType::L: return {251, 146, 60};
    default: return {60, 64, 76};
    }
}

// Spawn-orientation cells used only for hold/next previews.
struct PreviewShape {
    int count;
    int x[4];
    int y[4];
};

PreviewShape previewShape(PieceType type) {
    switch (type) {
    case PieceType::I: return {4, {0, 1, 2, 3}, {0, 0, 0, 0}};
    case PieceType::O: return {4, {0, 1, 0, 1}, {0, 0, 1, 1}};
    case PieceType::T: return {4, {1, 0, 1, 2}, {0, 1, 1, 1}};
    case PieceType::S: return {4, {1, 2, 0, 1}, {0, 0, 1, 1}};
    case PieceType::Z: return {4, {0, 1, 1, 2}, {0, 0, 1, 1}};
    case PieceType::J: return {4, {0, 0, 1, 2}, {0, 1, 1, 1}};
    case PieceType::L: return {4, {2, 0, 1, 2}, {0, 1, 1, 1}};
    default: return {0, {0, 0, 0, 0}, {0, 0, 0, 0}};
    }
}

void drawBlock(sf::RenderTarget& target, float x, float y, float size, sf::Color color, bool ghost) {
    sf::RectangleShape rect(sf::Vector2f(size - 2.f, size - 2.f));
    rect.setPosition(sf::Vector2f(x + 1.f, y + 1.f));
    if (ghost) {
        rect.setFillColor(sf::Color(color.r, color.g, color.b, 24));
        rect.setOutlineColor(sf::Color(color.r, color.g, color.b, 170));
        rect.setOutlineThickness(2.f);
        target.draw(rect);
        return;
    }
    rect.setFillColor(color);
    rect.setOutlineColor(sf::Color(static_cast<std::uint8_t>(color.r / 2),
                                   static_cast<std::uint8_t>(color.g / 2),
                                   static_cast<std::uint8_t>(color.b / 2)));
    rect.setOutlineThickness(2.f);
    target.draw(rect);

    sf::RectangleShape highlight(sf::Vector2f(size - 10.f, 4.f));
    highlight.setPosition(sf::Vector2f(x + 5.f, y + 5.f));
    highlight.setFillColor(sf::Color(255, 255, 255, 64));
    target.draw(highlight);
}

void drawText(sf::RenderTarget& target, const sf::Font& font, const std::string& text,
              unsigned size, sf::Color color, float x, float y, bool bold = false) {
    sf::Text t(font, text, size);
    t.setFillColor(color);
    t.setPosition(sf::Vector2f(x, y));
    if (bold) {
        t.setStyle(sf::Text::Style::Bold);
    }
    target.draw(t);
}

void drawPreview(sf::RenderTarget& target, PieceType type, float boxX, float boxY, float boxW, float boxH, float cell) {
    const PreviewShape shape = previewShape(type);
    if (shape.count == 0) {
        return;
    }
    int minX = shape.x[0];
    int maxX = shape.x[0];
    int minY = shape.y[0];
    int maxY = shape.y[0];
    for (int i = 1; i < shape.count; ++i) {
        minX = std::min(minX, shape.x[i]);
        maxX = std::max(maxX, shape.x[i]);
        minY = std::min(minY, shape.y[i]);
        maxY = std::max(maxY, shape.y[i]);
    }
    const float w = static_cast<float>(maxX - minX + 1) * cell;
    const float h = static_cast<float>(maxY - minY + 1) * cell;
    const float originX = boxX + (boxW - w) / 2.f;
    const float originY = boxY + (boxH - h) / 2.f;
    for (int i = 0; i < shape.count; ++i) {
        const float px = originX + static_cast<float>(shape.x[i] - minX) * cell;
        const float py = originY + static_cast<float>(maxY - shape.y[i]) * cell;
        drawBlock(target, px, py, cell, pieceColor(type), false);
    }
}

void drawOverlay(sf::RenderTarget& target, const sf::Font& font, const std::string& title,
                 const std::string& subtitle) {
    sf::RectangleShape shade(sf::Vector2f(static_cast<float>(tetris::BoardWidth * kCell),
                                          static_cast<float>(tetris::VisibleHeight * kCell)));
    shade.setPosition(sf::Vector2f(static_cast<float>(kBoardX), static_cast<float>(kBoardY)));
    shade.setFillColor(sf::Color(8, 10, 14, 200));
    target.draw(shade);

    const float centerX = static_cast<float>(kBoardX) + static_cast<float>(tetris::BoardWidth * kCell) / 2.f;
    const float centerY = static_cast<float>(kBoardY) + static_cast<float>(tetris::VisibleHeight * kCell) / 2.f;

    sf::Text titleText(font, title, 34);
    titleText.setStyle(sf::Text::Style::Bold);
    titleText.setFillColor(kTextColor);
    const sf::FloatRect tb = titleText.getLocalBounds();
    titleText.setOrigin(sf::Vector2f(tb.position.x + tb.size.x / 2.f, tb.position.y + tb.size.y / 2.f));
    titleText.setPosition(sf::Vector2f(centerX, centerY - 24.f));
    target.draw(titleText);

    sf::Text subText(font, subtitle, 15);
    subText.setFillColor(kMutedColor);
    const sf::FloatRect sb = subText.getLocalBounds();
    subText.setOrigin(sf::Vector2f(sb.position.x + sb.size.x / 2.f, sb.position.y + sb.size.y / 2.f));
    subText.setPosition(sf::Vector2f(centerX, centerY + 24.f));
    target.draw(subText);
}

void render(sf::RenderWindow& window, const sf::Font& font, const Snapshot& snap) {
    window.clear(kBackground);

    // Board background and grid.
    sf::RectangleShape boardBg(sf::Vector2f(static_cast<float>(tetris::BoardWidth * kCell),
                                            static_cast<float>(tetris::VisibleHeight * kCell)));
    boardBg.setPosition(sf::Vector2f(static_cast<float>(kBoardX), static_cast<float>(kBoardY)));
    boardBg.setFillColor(kBoardColor);
    boardBg.setOutlineColor(kGridColor);
    boardBg.setOutlineThickness(2.f);
    window.draw(boardBg);

    for (int x = 1; x < tetris::BoardWidth; ++x) {
        sf::RectangleShape line(sf::Vector2f(1.f, static_cast<float>(tetris::VisibleHeight * kCell)));
        line.setPosition(sf::Vector2f(static_cast<float>(kBoardX + x * kCell), static_cast<float>(kBoardY)));
        line.setFillColor(kGridColor);
        window.draw(line);
    }
    for (int y = 1; y < tetris::VisibleHeight; ++y) {
        sf::RectangleShape line(sf::Vector2f(static_cast<float>(tetris::BoardWidth * kCell), 1.f));
        line.setPosition(sf::Vector2f(static_cast<float>(kBoardX), static_cast<float>(kBoardY + y * kCell)));
        line.setFillColor(kGridColor);
        window.draw(line);
    }

    auto cellPos = [](int x, int y) -> sf::Vector2f {
        const int row = tetris::VisibleHeight - 1 - y;
        return sf::Vector2f(static_cast<float>(kBoardX + x * kCell),
                            static_cast<float>(kBoardY + row * kCell));
    };

    // Locked cells.
    for (int y = 0; y < tetris::VisibleHeight; ++y) {
        for (int x = 0; x < tetris::BoardWidth; ++x) {
            const PieceType type = snap.board[static_cast<std::size_t>(y * tetris::BoardWidth + x)];
            if (type != PieceType::None) {
                const sf::Vector2f p = cellPos(x, y);
                drawBlock(window, p.x, p.y, static_cast<float>(kCell), pieceColor(type), false);
            }
        }
    }

    // Ghost piece.
    for (int i = 0; i < snap.ghostCount; ++i) {
        const tetris::Cell& c = snap.ghost[static_cast<std::size_t>(i)];
        if (c.y >= 0 && c.y < tetris::VisibleHeight) {
            const sf::Vector2f p = cellPos(c.x, c.y);
            drawBlock(window, p.x, p.y, static_cast<float>(kCell), pieceColor(c.type), true);
        }
    }

    // Active piece.
    for (int i = 0; i < snap.activeCount; ++i) {
        const tetris::Cell& c = snap.active[static_cast<std::size_t>(i)];
        if (c.y >= 0 && c.y < tetris::VisibleHeight) {
            const sf::Vector2f p = cellPos(c.x, c.y);
            drawBlock(window, p.x, p.y, static_cast<float>(kCell), pieceColor(c.type), false);
        }
    }

    // Side panel.
    const float panelW = 200.f;
    drawText(window, font, "HOLD", 15, kMutedColor, static_cast<float>(kPanelX), 48.f, true);
    drawPreview(window, snap.hold, static_cast<float>(kPanelX), 72.f, panelW, 72.f, 22.f);

    drawText(window, font, "NEXT", 15, kMutedColor, static_cast<float>(kPanelX), 160.f, true);
    for (int i = 0; i < tetris::NextCount; ++i) {
        drawPreview(window, snap.next[static_cast<std::size_t>(i)], static_cast<float>(kPanelX),
                    184.f + static_cast<float>(i) * 62.f, panelW, 56.f, 18.f);
    }

    drawText(window, font, "SCORE", 15, kMutedColor, static_cast<float>(kPanelX), 512.f, true);
    drawText(window, font, std::to_string(snap.score), 26, kTextColor, static_cast<float>(kPanelX), 532.f, true);

    drawText(window, font, "LINES", 15, kMutedColor, static_cast<float>(kPanelX), 578.f, true);
    drawText(window, font, std::to_string(snap.lines), 20, kTextColor, static_cast<float>(kPanelX), 596.f);

    drawText(window, font, "LEVEL", 15, kMutedColor, static_cast<float>(kPanelX + 100), 578.f, true);
    drawText(window, font, std::to_string(snap.level), 20, kTextColor, static_cast<float>(kPanelX + 100), 596.f);

    drawText(window, font, "P pause  R restart", 13, kMutedColor, static_cast<float>(kPanelX), 656.f);
    drawText(window, font, "Arrows move  Space drop", 13, kMutedColor, static_cast<float>(kPanelX), 676.f);

    if (snap.phase == tetris::Phase::Start) {
        drawOverlay(window, font, "TETRIS", "Enter or move to start");
    } else if (snap.phase == tetris::Phase::Paused) {
        drawOverlay(window, font, "PAUSED", "P or Enter to resume");
    } else if (snap.phase == tetris::Phase::GameOver) {
        drawOverlay(window, font, "GAME OVER", "Score " + std::to_string(snap.score) + " - R to restart");
    }
}

} // namespace

int main() {
    sf::RenderWindow window(sf::VideoMode({kWindowW, kWindowH}), "Tetris");
    window.setFramerateLimit(60);

    sf::Font font;
    const std::string fontPath = std::string(TETRIS_ASSET_DIR) + "/DejaVuSansMono.ttf";
    if (!font.openFromFile(fontPath)) {
        std::fprintf(stderr, "Failed to load font: %s\n", fontPath.c_str());
        return 1;
    }

    std::random_device rd;
    auto freshSeed = [&rd]() -> std::uint64_t {
        return (static_cast<std::uint64_t>(rd()) << 32) ^ static_cast<std::uint64_t>(rd());
    };

    tetris::Game game(freshSeed());
    auto last = std::chrono::steady_clock::now();
    bool leftDown = false;
    bool rightDown = false;
    bool downDown = false;

    while (window.isOpen()) {
        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                window.close();
            } else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                using sf::Keyboard::Key;
                switch (key->code) {
                case Key::Left:
                    if (!leftDown) {
                        leftDown = true;
                        game.handle(Action::MoveLeft);
                    }
                    break;
                case Key::Right:
                    if (!rightDown) {
                        rightDown = true;
                        game.handle(Action::MoveRight);
                    }
                    break;
                case Key::Down:
                    if (!downDown) {
                        downDown = true;
                        game.handle(Action::SoftDropOn);
                    }
                    break;
                case Key::Space: game.handle(Action::HardDrop); break;
                case Key::Up:
                case Key::X: game.handle(Action::RotateCW); break;
                case Key::Z:
                case Key::LControl:
                case Key::RControl: game.handle(Action::RotateCCW); break;
                case Key::A: game.handle(Action::Rotate180); break;
                case Key::C:
                case Key::LShift:
                case Key::RShift: game.handle(Action::Hold); break;
                case Key::P:
                case Key::Escape: game.handle(Action::Pause); break;
                case Key::R: game.reset(freshSeed()); break;
                case Key::Enter: game.handle(Action::Confirm); break;
                default: break;
                }
            } else if (const auto* key = event->getIf<sf::Event::KeyReleased>()) {
                using sf::Keyboard::Key;
                if (key->code == Key::Left && leftDown) {
                    leftDown = false;
                    game.handle(Action::MoveLeftRelease);
                } else if (key->code == Key::Right && rightDown) {
                    rightDown = false;
                    game.handle(Action::MoveRightRelease);
                } else if (key->code == Key::Down && downDown) {
                    downDown = false;
                    game.handle(Action::SoftDropOff);
                }
            }
        }

        const auto now = std::chrono::steady_clock::now();
        auto dt = std::chrono::duration_cast<std::chrono::nanoseconds>(now - last);
        last = now;
        if (dt > std::chrono::milliseconds(100)) {
            dt = std::chrono::milliseconds(100);
        }
        game.update(dt);

        render(window, font, game.snapshot());
        window.display();
    }

    return 0;
}
