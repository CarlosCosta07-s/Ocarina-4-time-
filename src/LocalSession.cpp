#include "party/LocalSession.hpp"

#include <algorithm>
#include <cmath>

namespace party {

LocalSession::LocalSession() {
    Reset();
}

JoinResult LocalSession::JoinControllerPort(std::uint8_t controllerPort) {
    if (controllerPort >= kMaxControllerPorts) {
        return JoinResult::InvalidControllerPort;
    }

    if (FindPlayerForControllerPort(controllerPort).has_value()) {
        return JoinResult::AlreadyJoined;
    }

    // Player IDs are permanently bound to physical controller ports.
    // Shipwright routes the original Link input through port 0, so a secondary
    // controller must never occupy player slot 0.
    LocalPlayerSlot& slot = mPlayers[controllerPort];
    if (slot.active) {
        return JoinResult::AlreadyJoined;
    }

    slot.playerId = controllerPort;
    slot.controllerPort = controllerPort;
    slot.active = true;
    ++mPlayerCount;
    return JoinResult::Joined;
}

bool LocalSession::LeavePlayer(std::uint8_t playerId) {
    if (playerId >= kMaxLocalPlayers || !mPlayers[playerId].active) {
        return false;
    }

    mPlayers[playerId].active = false;
    mPlayers[playerId].controllerPort = 0;
    --mPlayerCount;
    return true;
}

bool LocalSession::LeaveControllerPort(std::uint8_t controllerPort) {
    const auto playerId = FindPlayerForControllerPort(controllerPort);
    return playerId.has_value() && LeavePlayer(*playerId);
}

void LocalSession::Reset() {
    mPlayerCount = 0;
    for (std::uint8_t i = 0; i < kMaxLocalPlayers; ++i) {
        mPlayers[i] = {i, 0, false};
    }
}

std::optional<std::uint8_t> LocalSession::FindPlayerForControllerPort(std::uint8_t controllerPort) const {
    for (const LocalPlayerSlot& player : mPlayers) {
        if (player.active && player.controllerPort == controllerPort) {
            return player.playerId;
        }
    }
    return std::nullopt;
}

const LocalPlayerSlot* LocalSession::GetPlayer(std::uint8_t playerId) const {
    if (playerId >= kMaxLocalPlayers || !mPlayers[playerId].active) {
        return nullptr;
    }
    return &mPlayers[playerId];
}

const std::array<LocalPlayerSlot, kMaxLocalPlayers>& LocalSession::GetPlayers() const {
    return mPlayers;
}

std::uint8_t LocalSession::GetPlayerCount() const {
    return mPlayerCount;
}

bool LocalSession::IsActive() const {
    return mPlayerCount > 0;
}

StickInput NormalizeStick(float x, float y, float deadzone) {
    if (!std::isfinite(x)) {
        x = 0.0F;
    }
    if (!std::isfinite(y)) {
        y = 0.0F;
    }
    if (!std::isfinite(deadzone)) {
        deadzone = 0.12F;
    }

    x = std::clamp(x, -1.0F, 1.0F);
    y = std::clamp(y, -1.0F, 1.0F);
    deadzone = std::clamp(deadzone, 0.0F, 0.95F);

    const float magnitude = std::sqrt(x * x + y * y);
    if (magnitude <= deadzone || magnitude <= 0.000001F) {
        return {};
    }

    const float normalizedMagnitude = std::min(1.0F, (magnitude - deadzone) / (1.0F - deadzone));
    const float scale = normalizedMagnitude / magnitude;
    return {x * scale, y * scale};
}

} // namespace party
