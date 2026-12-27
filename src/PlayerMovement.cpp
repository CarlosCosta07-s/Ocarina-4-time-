#include "party/PlayerMovement.hpp"

#include <algorithm>
#include <cmath>

namespace party {
namespace {

float SafeNonNegative(float value, float fallback) {
    return std::isfinite(value) ? std::max(0.0F, value) : fallback;
}

float MoveToward(float current, float target, float maximumDelta) {
    const float delta = target - current;
    if (std::fabs(delta) <= maximumDelta) {
        return target;
    }
    return current + std::copysign(maximumDelta, delta);
}

} // namespace

void UpdatePlayerMovement(PlayerState& player, const PlayerFrameInput& input, float cameraYaw,
                          float deltaSeconds, const PlayerMovementSettings& settings) {
    if (!input.active || player.motion != PlayerMotion::Free) {
        return;
    }

    const float dt = std::isfinite(deltaSeconds) ? std::clamp(deltaSeconds, 0.0F, 0.05F) : 0.0F;
    if (dt <= 0.0F) {
        return;
    }

    const float yaw = std::isfinite(cameraYaw) ? cameraYaw : 0.0F;
    const float stickX = std::isfinite(input.move.x) ? input.move.x : 0.0F;
    const float stickY = std::isfinite(input.move.y) ? input.move.y : 0.0F;
    float localMagnitude = std::sqrt(stickX * stickX + stickY * stickY);
    if (localMagnitude > 1.0F) {
        localMagnitude = 1.0F;
    }

    const float sine = std::sin(yaw);
    const float cosine = std::cos(yaw);
    float directionX = stickX * cosine + stickY * sine;
    float directionZ = -stickX * sine + stickY * cosine;
    const float directionMagnitude = std::sqrt(directionX * directionX + directionZ * directionZ);
    if (directionMagnitude > 0.0001F) {
        directionX /= directionMagnitude;
        directionZ /= directionMagnitude;
    } else {
        directionX = 0.0F;
        directionZ = 0.0F;
    }

    const float maxSpeed = SafeNonNegative(settings.maximumSpeed, 185.0F);
    const float acceleration = SafeNonNegative(settings.groundAcceleration, 900.0F);
    const float deceleration = SafeNonNegative(settings.groundDeceleration, 1100.0F);
    const float facingDeadzone = SafeNonNegative(settings.facingDeadzone, 0.08F);
    const float targetSpeed = maxSpeed * localMagnitude;
    const float targetVelocityX = directionX * targetSpeed;
    const float targetVelocityZ = directionZ * targetSpeed;
    const bool hasMovementInput = localMagnitude > facingDeadzone;
    const float rate = hasMovementInput ? acceleration : deceleration;
    const float maximumDelta = rate * dt;

    player.velocity.x = MoveToward(player.velocity.x, targetVelocityX, maximumDelta);
    player.velocity.z = MoveToward(player.velocity.z, targetVelocityZ, maximumDelta);

    if (hasMovementInput && directionMagnitude > 0.0001F) {
        player.facingX = directionX;
        player.facingZ = directionZ;
    }

    player.position.x += player.velocity.x * dt;
    player.position.z += player.velocity.z * dt;
}

} // namespace party
