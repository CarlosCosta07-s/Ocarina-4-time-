#pragma once

#include <cstdint>
#include <vector>

namespace party {

struct Viewport {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

enum class TwoPlayerLayout : std::uint8_t {
    SideBySide,
    Stacked,
};

// Returns integer pixel rectangles covering the output without overlap.
// Player order is stable and starts at the top-left.
std::vector<Viewport> ComputeViewports(int width, int height, unsigned playerCount,
                                       TwoPlayerLayout twoPlayerLayout = TwoPlayerLayout::SideBySide);

} // namespace party
