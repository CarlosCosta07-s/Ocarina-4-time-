#include "party/PartyRuntime.hpp"
#include "party/PartyInteraction.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace party {
namespace {

constexpr float kSharedCameraHeightOffset = 40.0F;
constexpr float kSharedCameraBaseDistance = 260.0F;
constexpr float kSharedCameraDistanceScale = 1.65F;
constexpr float kSharedCameraMaximumDistance = 1800.0F;

// Values are expressed in OoT world units. Toss speeds are world-units/second;
// the Shipwright actor adapter converts them to the engine's per-frame values.
constexpr InteractionRules kRuntimeInteractionRules{
    80.0F,  // horizontal grab range
    64.0F,  // maximum vertical separation
    40.0F,  // carry height
    420.0F, // horizontal toss speed
    720.0F, // vertical toss impulse
    600.0F, // reserved for standalone interaction simulation
    0.0F,   // reserved for standalone interaction simulation
};

void ProcessPartyInteractions(PlayerContextRegistry& contexts) {
    std::vector<PlayerState> players;
    players.reserve(kMaxLocalPlayers);

    for (std::uint8_t playerId = 0; playerId < kMaxLocalPlayers; ++playerId) {
        const PlayerContext* context = contexts.Get(playerId);
        if (context != nullptr) {
            players.push_back(context->player);
        }
    }

    SanitizeInteractions(players);

    const float maximumRangeSquared =
        kRuntimeInteractionRules.grabRange * kRuntimeInteractionRules.grabRange;

    for (PlayerState& carrier : players) {
        const PlayerContext* context = contexts.Get(carrier.id);
        if (context == nullptr || !context->input.active) {
            continue;
        }

        if (context->input.tossPressed) {
            TossCarried(players, carrier.id, kRuntimeInteractionRules);
        }

        if (!context->input.grabPressed || carrier.motion != PlayerMotion::Free ||
            carrier.carrying.has_value()) {
            continue;
        }

        std::uint8_t nearestPlayerId = 0xFFU;
        float nearestDistanceSquared = maximumRangeSquared;

        for (const PlayerState& candidate : players) {
            // Slot 0 is the real Shipwright Link. It participates as both carrier
            // and passenger; the Shipwright bridge applies its passenger state.
            const PlayerContext* candidateContext = contexts.Get(candidate.id);
            if (candidateContext == nullptr || candidateContext->remote ||
                candidate.id == carrier.id || candidate.motion != PlayerMotion::Free ||
                candidate.carrying.has_value() || candidate.carriedBy.has_value()) {
                continue;
            }

            const float dx = candidate.position.x - carrier.position.x;
            const float dy = std::fabs(candidate.position.y - carrier.position.y);
            const float dz = candidate.position.z - carrier.position.z;
            const float distanceSquared = dx * dx + dz * dz;
            if (std::isfinite(distanceSquared) && std::isfinite(dy) &&
                dy <= kRuntimeInteractionRules.grabVerticalRange &&
                distanceSquared < nearestDistanceSquared) {
                nearestDistanceSquared = distanceSquared;
                nearestPlayerId = candidate.id;
            }
        }

        if (nearestPlayerId != 0xFFU) {
            TryGrab(players, carrier.id, nearestPlayerId, kRuntimeInteractionRules);
        }
    }

    SanitizeInteractions(players);
    UpdateCarriedPlayers(players, kRuntimeInteractionRules.carryOffsetY, 24.0F);

    for (const PlayerState& player : players) {
        if (PlayerContext* context = contexts.Get(player.id)) {
            context->player = player;
        }
    }
}

} // namespace

PartyFrameResult PartyRuntime::TickPads(ControllerPadArray pads, int outputWidth, int outputHeight,
                                        float deltaSeconds, const PlayerInputSettings& inputSettings,
                                        const CameraRigSettings& cameraSettings,
                                        TwoPlayerLayout twoPlayerLayout) {
    PartyFrameResult result{};
    if (mOnlineSession.IsInRoom() || mOnlineControlsReserved) {
        // Online sessions currently use one character per network connection;
        // reserve slots 1-3 from the moment online mode is requested, including
        // connection and reconnection periods, while preserving local Link on port 0.
        for (std::uint8_t port = 1; port < kMaxControllerPorts; ++port) {
            pads[port] = {};
        }
    }
    result.sessionEvents = UpdateLocalSession(mSession, pads);
    result.playerInputs = ReadPlayerInputs(mSession, pads, inputSettings);

    if (outputWidth > 0 && outputHeight > 0) {
        mLastValidFullViewport = {0, 0, outputWidth, outputHeight};
    }
    mContexts.Sync(mSession, result.playerInputs, outputWidth, outputHeight, twoPlayerLayout, mDisplayMode);
    mContexts.SyncRemote(mOnlineSession, outputWidth, outputHeight, twoPlayerLayout, mDisplayMode);
    ProcessPartyInteractions(mContexts);

    mContexts.UpdateCameras(deltaSeconds, cameraSettings);
    if (mDisplayMode == DisplayMode::SingleScreen && mContexts.GetActiveCount() > 0) {
        UpdateSharedCamera(deltaSeconds, cameraSettings);
        result.sharedCameraActive = true;
        result.sharedViewport = mLastValidFullViewport;
        result.sharedCameraPose = BuildCameraPose(mSharedCamera, mSharedCameraDistance);
    } else if (mContexts.GetActiveCount() == 0) {
        mSharedCamera.initialized = false;
        mSharedCameraDistance = kSharedCameraBaseDistance;
    }

    result.activePlayers = mContexts.GetActiveCount();
    result.globalActionOwner = mContexts.GetGlobalActionOwner();
    result.displayMode = mDisplayMode;
    return result;
}

void PartyRuntime::UpdateSharedCamera(float deltaSeconds, const CameraRigSettings& settings) {
    const auto& contexts = mContexts.GetAll();
    Vec3 focus{};
    float facingX = 0.0F;
    float facingZ = 0.0F;
    float maxRadius = 0.0F;
    std::uint8_t playerCount = 0;
    const PlayerContext* cameraLeader = nullptr;

    for (const PlayerContext& context : contexts) {
        if (!context.active) {
            continue;
        }

        focus.x += context.player.position.x;
        focus.y += context.player.position.y;
        focus.z += context.player.position.z;
        facingX += context.player.facingX;
        facingZ += context.player.facingZ;
        ++playerCount;

        if (cameraLeader == nullptr || context.playerId < cameraLeader->playerId) {
            cameraLeader = &context;
        }
    }

    if (playerCount == 0U || cameraLeader == nullptr) {
        mSharedCamera.initialized = false;
        mSharedCameraDistance = kSharedCameraBaseDistance;
        return;
    }

    const float inverseCount = 1.0F / static_cast<float>(playerCount);
    focus.x *= inverseCount;
    focus.y = focus.y * inverseCount + kSharedCameraHeightOffset;
    focus.z *= inverseCount;

    for (const PlayerContext& context : contexts) {
        if (!context.active) {
            continue;
        }
        const float dx = context.player.position.x - focus.x;
        const float dy = context.player.position.y - (focus.y - kSharedCameraHeightOffset);
        const float dz = context.player.position.z - focus.z;
        const float radius = std::sqrt(dx * dx + dy * dy + dz * dz);
        maxRadius = std::max(maxRadius, radius);
    }

    if (std::fabs(facingX) + std::fabs(facingZ) < 0.0001F) {
        facingX = cameraLeader->player.facingX;
        facingZ = cameraLeader->player.facingZ;
    }
    const float groupFacingYaw = std::atan2(facingX, facingZ);
    const CameraRigInput sharedInput = {
        cameraLeader->input.active ? cameraLeader->input.look.x : 0.0F,
        cameraLeader->input.active ? cameraLeader->input.look.y : 0.0F,
        cameraLeader->input.active && cameraLeader->input.recenterCameraPressed,
    };

    UpdateCameraRig(mSharedCamera, focus, groupFacingYaw, sharedInput, deltaSeconds, settings);
    mSharedCameraDistance = std::clamp(
        kSharedCameraBaseDistance + maxRadius * kSharedCameraDistanceScale,
        kSharedCameraBaseDistance, kSharedCameraMaximumDistance);
}

LocalSession& PartyRuntime::GetSession() {
    return mSession;
}

const LocalSession& PartyRuntime::GetSession() const {
    return mSession;
}

PlayerContextRegistry& PartyRuntime::GetContexts() {
    return mContexts;
}

const PlayerContextRegistry& PartyRuntime::GetContexts() const {
    return mContexts;
}

OnlineSession& PartyRuntime::GetOnlineSession() {
    return mOnlineSession;
}

const OnlineSession& PartyRuntime::GetOnlineSession() const {
    return mOnlineSession;
}

void PartyRuntime::SetDisplayMode(DisplayMode mode) {
    if (mDisplayMode == mode) {
        return;
    }
    mDisplayMode = mode;
    if (mDisplayMode == DisplayMode::SingleScreen) {
        mSharedCamera.initialized = false;
        mSharedCameraDistance = kSharedCameraBaseDistance;
    }
}

DisplayMode PartyRuntime::GetDisplayMode() const {
    return mDisplayMode;
}

void PartyRuntime::SetOnlineControlsReserved(bool reserved) {
    mOnlineControlsReserved = reserved;
}

bool PartyRuntime::AreOnlineControlsReserved() const {
    return mOnlineControlsReserved;
}

const CameraRig& PartyRuntime::GetSharedCameraRig() const {
    return mSharedCamera;
}

CameraPose PartyRuntime::GetSharedCameraPose() const {
    return BuildCameraPose(mSharedCamera, mSharedCameraDistance);
}

void PartyRuntime::Reset() {
    mInputAdapter.Reset();
    mSession.Reset();
    mOnlineSession.Reset();
    mOnlineControlsReserved = false;
    mContexts.Reset();
    mSharedCamera = {};
    mSharedCameraDistance = kSharedCameraBaseDistance;
    mLastValidFullViewport = {};
}

} // namespace party
