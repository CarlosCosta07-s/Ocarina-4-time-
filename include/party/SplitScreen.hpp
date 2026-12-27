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

enum class DisplayMode : std::uint8_t {
    SingleScreen,
    SplitScreen,
};

std::vector<Viewport> ComputeViewports(int width, int height, unsigned playerCount,
                                       TwoPlayerLayout twoPlayerLayout = TwoPlayerLayout::SideBySide);

} // namespace party
