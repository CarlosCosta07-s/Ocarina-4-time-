#include "party/ShipwrightMovementAdapter.hpp"

#include <cassert>
#include <cmath>
#include <limits>

namespace {

constexpr float kPi = 3.14159265358979323846F;

bool Near(float lhs, float rhs, float epsilon = 0.0001F) {
    return std::fabs(lhs - rhs) <= epsilon;
}

party::PlayerFrameInput MakeInput(float x, float y, bool active = true) {
    party::PlayerFrameInput input{};
    input.active = active;
    input.move = {x, y};
    return input;
}

} // namespace

int main() {
    using party::BuildShipwrightMovementCommand;

    {
        const auto command = BuildShipwrightMovementCommand(MakeInput(0.0F, 1.0F), 0.0F);
        assert(command.hasDirection);
        assert(Near(command.speedXZ, 5.0F));
        assert(Near(command.yawRadians, 0.0F));
    }

    {
        const auto command = BuildShipwrightMovementCommand(MakeInput(1.0F, 0.0F), 0.0F);
        assert(command.hasDirection);
        assert(Near(command.speedXZ, 5.0F));
        assert(Near(command.yawRadians, kPi * 0.5F));
    }

    {
        const auto command = BuildShipwrightMovementCommand(MakeInput(0.0F, 1.0F), kPi * 0.5F);
        assert(command.hasDirection);
        assert(Near(command.yawRadians, kPi * 0.5F));
    }

    {
        const auto command = BuildShipwrightMovementCommand(MakeInput(1.0F, 1.0F), 0.0F);
        assert(command.hasDirection);
        assert(Near(command.speedXZ, 5.0F));
        assert(Near(command.yawRadians, kPi * 0.25F));
    }

    {
        const auto command = BuildShipwrightMovementCommand(MakeInput(0.05F, 0.0F), 0.0F);
        assert(!command.hasDirection);
        assert(Near(command.speedXZ, 0.0F));
    }

    {
        const auto command = BuildShipwrightMovementCommand(MakeInput(1.0F, 0.0F, false), 0.0F);
        assert(!command.hasDirection);
        assert(Near(command.speedXZ, 0.0F));
    }

    {
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const auto command = BuildShipwrightMovementCommand(MakeInput(nan, 1.0F), nan);
        assert(command.hasDirection);
        assert(std::isfinite(command.speedXZ));
        assert(std::isfinite(command.yawRadians));
        assert(Near(command.yawRadians, 0.0F));
    }

    {
        const auto command = BuildShipwrightMovementCommand(
            MakeInput(0.0F, 1.0F), 0.0F, {2.5F, 0.12F});
        assert(command.hasDirection);
        assert(Near(command.speedXZ, 2.5F));
    }

    return 0;
}
