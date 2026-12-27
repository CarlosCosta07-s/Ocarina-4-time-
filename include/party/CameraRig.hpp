#pragma once

#include "party/Types.hpp"

namespace party {

struct CameraRigInput {
    float lookX = 0.0F;
    float lookY = 0.0F;
    bool recenter = false;
};

struct CameraRigSettings {
    float lookDeadzone = 0.12F;
    float lookSensitivity = 2.4F;
    float followSpeed = 12.0F;
    float recenterSpeed = 5.0F;
    float minPitch = -0.72F;
    float maxPitch = 0.48F;
    float defaultPitch = -0.16F;
};

struct CameraRig {
    Vec3 focus{};
    float yaw = 0.0F;
    float pitch = -0.16F;
    bool initialized = false;
};

void UpdateCameraRig(CameraRig& rig, const Vec3& playerFocus, float playerFacingYaw,
                     const CameraRigInput& input, float deltaSeconds,
                     const CameraRigSettings& settings = {});

} // namespace party
