#include "party/SplitScreen.hpp"

#include <stdexcept>

namespace party {

std::vector<Viewport> ComputeViewports(int width, int height, unsigned playerCount,
                                       TwoPlayerLayout twoPlayerLayout) {
    if (width <= 0 || height <= 0) {
        throw std::invalid_argument("viewport dimensions must be positive");
    }
    if (playerCount == 0 || playerCount > 4) {
        throw std::invalid_argument("player count must be between one and four");
    }

    if (playerCount == 1) {
        return {{0, 0, width, height}};
    }

    if (playerCount == 2) {
        if (twoPlayerLayout == TwoPlayerLayout::SideBySide) {
            const int leftWidth = width / 2;
            return {{0, 0, leftWidth, height}, {leftWidth, 0, width - leftWidth, height}};
        }
        const int topHeight = height / 2;
        return {{0, 0, width, topHeight}, {0, topHeight, width, height - topHeight}};
    }

    const int leftWidth = width / 2;
    const int rightWidth = width - leftWidth;
    const int topHeight = height / 2;
    const int bottomHeight = height - topHeight;

    if (playerCount == 3) {
        return {{0, 0, leftWidth, topHeight},
                {leftWidth, 0, rightWidth, topHeight},
                {0, topHeight, width, bottomHeight}};
    }

    return {{0, 0, leftWidth, topHeight},
            {leftWidth, 0, rightWidth, topHeight},
            {0, topHeight, leftWidth, bottomHeight},
            {leftWidth, topHeight, rightWidth, bottomHeight}};
}

} // namespace party
