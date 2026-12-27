#pragma once

#include "party/InputBridge.hpp"
#include "party/Types.hpp"

namespace party {

struct PlayerMovementSettings {
    float maximumSpeed = 185.0F;
    float groundAcceleration = 900.0F;
    float groundDeceleration = 1100.0F;
    float facingDeadzone = 0.08F;
};

// Advances the standalone local-player movement model. The direction is
// camera-relative, while facing and velocity are stored in world space.
// Carried and airborne states are owned by PartyInteraction and are untouched.
void UpdatePlayerMovement(PlayerState& player, const PlayerFrameInput& input, float cameraYaw,
                          float deltaSeconds, const PlayerMovementSettings& settings = {});

} // namespace party
