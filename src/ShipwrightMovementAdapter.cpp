#include "party/ShipwrightMovementAdapter.hpp"

#include <algorithm>
#include <cmath>

namespace party {
namespace {

float FiniteOr(float value, float fallback) {
    return std::isfinite(value) ? value : fallback;
}

} // namespace

ShipwrightMovementCommand BuildShipwrightMovementCommand(
    const PlayerFrameInput& input, float cameraYaw,
    const ShipwrightMovementSettings& settings) {
    if (!input.active) {
        return {};
    }

    float stickX = FiniteOr(input.move.x, 0.0F);
    float stickY = FiniteOr(input.move.y, 0.0F);
    float magnitude = std::hypot(stickX, stickY);

    if (!std::isfinite(magnitude) || magnitude <= 0.0001F) {
        return {};
    }

    if (magnitude > 1.0F) {
        stickX /= magnitude;
        stickY /= magnitude;
        magnitude = 1.0F;
    }

    const float deadzone = std::clamp(FiniteOr(settings.movementDeadzone, 0.12F), 0.0F, 1.0F);
    if (magnitude <= deadzone) {
        return {};
    }

    const float yaw = FiniteOr(cameraYaw, 0.0F);
    const float sine = std::sin(yaw);
    const float cosine = std::cos(yaw);
    const float worldX = stickX * cosine + stickY * sine;
    const float worldZ = -stickX * sine + stickY * cosine;
    const float directionLength = std::hypot(worldX, worldZ);

    if (!std::isfinite(directionLength) || directionLength <= 0.0001F) {
        return {};
    }

    const float maximumSpeed = FiniteOr(settings.maximumSpeed, 5.0F);
    const float safeMaximumSpeed = maximumSpeed > 0.0F ? maximumSpeed : 5.0F;
    const float speed = safeMaximumSpeed * magnitude;
    if (!std::isfinite(speed)) {
        return {};
    }

    return {
        speed,
        std::atan2(worldX / directionLength, worldZ / directionLength),
        true,
    };
}

} // namespace party
