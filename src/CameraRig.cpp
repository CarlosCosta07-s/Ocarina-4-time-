#include "party/CameraRig.hpp"
#include "party/LocalSession.hpp"

#include <algorithm>
#include <cmath>

namespace party {
namespace {

constexpr float kPi = 3.14159265358979323846F;
constexpr float kTau = 2.0F * kPi;

float WrapAngle(float angle) {
    angle = std::fmod(angle + kPi, kTau);
    if (angle < 0.0F) {
        angle += kTau;
    }
    return angle - kPi;
}

float SmoothFactor(float speed, float deltaSeconds) {
    if (!std::isfinite(speed) || !std::isfinite(deltaSeconds) || speed <= 0.0F || deltaSeconds <= 0.0F) {
        return 0.0F;
    }
    return 1.0F - std::exp(-speed * deltaSeconds);
}

} // namespace

void UpdateCameraRig(CameraRig& rig, const Vec3& playerFocus, float playerFacingYaw,
                     const CameraRigInput& input, float deltaSeconds,
                     const CameraRigSettings& settings) {
    const float dt = std::isfinite(deltaSeconds) ? std::clamp(deltaSeconds, 0.0F, 0.1F) : 0.0F;
    const float facingYaw = std::isfinite(playerFacingYaw) ? playerFacingYaw : rig.yaw;
    const float configuredMinPitch = std::isfinite(settings.minPitch) ? settings.minPitch : -0.72F;
    const float configuredMaxPitch = std::isfinite(settings.maxPitch) ? settings.maxPitch : 0.48F;
    const float minPitch = std::min(configuredMinPitch, configuredMaxPitch);
    const float maxPitch = std::max(configuredMinPitch, configuredMaxPitch);
    const float defaultPitch = std::isfinite(settings.defaultPitch) ? settings.defaultPitch : -0.16F;
    const Vec3 safeFocus = {
        std::isfinite(playerFocus.x) ? playerFocus.x : rig.focus.x,
        std::isfinite(playerFocus.y) ? playerFocus.y : rig.focus.y,
        std::isfinite(playerFocus.z) ? playerFocus.z : rig.focus.z,
    };

    if (!rig.initialized) {
        rig.focus = safeFocus;
        rig.yaw = WrapAngle(facingYaw);
        rig.pitch = std::clamp(defaultPitch, minPitch, maxPitch);
        rig.initialized = true;
    }

    const StickInput look = NormalizeStick(input.lookX, input.lookY, settings.lookDeadzone);
    const float sensitivity = std::isfinite(settings.lookSensitivity) ? settings.lookSensitivity : 0.0F;
    rig.yaw = WrapAngle(rig.yaw - look.x * sensitivity * dt);
    rig.pitch = std::clamp(rig.pitch + look.y * sensitivity * dt, minPitch, maxPitch);

    if (input.recenter) {
        const float yawDifference = WrapAngle(facingYaw - rig.yaw);
        rig.yaw = WrapAngle(rig.yaw + yawDifference * SmoothFactor(settings.recenterSpeed, dt));
        rig.pitch += (std::clamp(defaultPitch, minPitch, maxPitch) - rig.pitch) *
                     SmoothFactor(settings.recenterSpeed, dt);
    }

    const float follow = SmoothFactor(settings.followSpeed, dt);
    rig.focus.x += (safeFocus.x - rig.focus.x) * follow;
    rig.focus.y += (safeFocus.y - rig.focus.y) * follow;
    rig.focus.z += (safeFocus.z - rig.focus.z) * follow;
}

} // namespace party
