#pragma once

#include "party/InputBridge.hpp"

namespace party {

struct ShipwrightMovementSettings {
    float maximumSpeed = 5.0F;
    float movementDeadzone = 0.12F;
};

struct ShipwrightMovementCommand {
    float speedXZ = 0.0F;
    float yawRadians = 0.0F;
    bool hasDirection = false;
};

// Converts camera-relative local input into parameters for Actor_MoveXZGravity.
// Scene collision and gravity remain owned by Shipwright.
ShipwrightMovementCommand BuildShipwrightMovementCommand(
    const PlayerFrameInput& input, float cameraYaw,
    const ShipwrightMovementSettings& settings = {});

} // namespace party
