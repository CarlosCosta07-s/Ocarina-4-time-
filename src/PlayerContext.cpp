#include "party/PlayerContext.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace party {

void PlayerContextRegistry::Sync(const LocalSession& session, const PlayerInputArray& inputs, int outputWidth,
                                 int outputHeight, TwoPlayerLayout twoPlayerLayout, DisplayMode displayMode) {
    mActiveCount = 0;
    mGlobalActionOwner.reset();

    for (const LocalPlayerSlot& slot : session.GetPlayers()) {
        if (!slot.active || slot.playerId >= mContexts.size()) {
            continue;
        }

        PlayerContext& context = mContexts[slot.playerId];
        if (!context.active || context.controllerPort != slot.controllerPort) {
            context = {};
            context.active = true;
            context.playerId = slot.playerId;
            context.controllerPort = slot.controllerPort;
            context.player.id = slot.playerId;
        }

        context.input = inputs[slot.playerId];
        context.input.active = context.input.active && context.input.controllerPort == slot.controllerPort;
        ++mActiveCount;

        if (!mGlobalActionOwner.has_value() || slot.playerId < *mGlobalActionOwner) {
            mGlobalActionOwner = slot.playerId;
        }
    }

    for (std::uint8_t playerId = 0; playerId < mContexts.size(); ++playerId) {
        const LocalPlayerSlot* slot = session.GetPlayer(playerId);
        if (slot == nullptr && !mContexts[playerId].remote) {
            mContexts[playerId] = {};
            mContexts[playerId].playerId = playerId;
        }
    }

    if (outputWidth > 0 && outputHeight > 0) {
        mLastValidFullViewport = {0, 0, outputWidth, outputHeight};
    }

    if (mActiveCount == 0) {
        return;
    }

    if (displayMode == DisplayMode::SingleScreen) {
        if (mLastValidFullViewport.width > 0 && mLastValidFullViewport.height > 0) {
            for (PlayerContext& context : mContexts) {
                if (context.active) {
                    context.viewport = mLastValidFullViewport;
                }
            }
        }
        return;
    }

    if (outputWidth <= 0 || outputHeight <= 0) {
        return;
    }

    const std::vector<Viewport> viewports =
        ComputeViewports(outputWidth, outputHeight, mActiveCount, twoPlayerLayout);
    std::size_t viewportIndex = 0;
    for (std::uint8_t playerId = 0; playerId < mContexts.size(); ++playerId) {
        PlayerContext& context = mContexts[playerId];
        if (!context.active) {
            continue;
        }
        context.viewport = viewports[viewportIndex++];
    }
}

void PlayerContextRegistry::SyncRemote(const OnlineSession& onlineSession, int outputWidth, int outputHeight,
                                       TwoPlayerLayout twoPlayerLayout, DisplayMode displayMode) {
    for (std::uint8_t playerId = 0; playerId < kMaxLocalPlayers; ++playerId) {
        PlayerContext& context = mContexts[playerId];
        if (context.active && !context.remote) {
            continue;
        }

        const RemotePlayer* remote = onlineSession.GetRemotePlayer(playerId);
        if (remote == nullptr || !remote->hasSnapshot) {
            if (context.remote) {
                context = {};
                context.playerId = playerId;
            }
            continue;
        }

        if (!context.active || !context.remote) {
            context = {};
        }
        context.active = true;
        context.remote = true;
        context.remoteSceneId = remote->sceneId;
        context.remoteRoomId = remote->roomId;
        context.playerId = playerId;
        context.controllerPort = 0xFFU;
        context.input = {};
        context.input.playerId = playerId;
        context.player = remote->player;
        context.hasRemoteVisual = remote->hasVisualState;
        if (remote->hasVisualState) {
            context.remoteVisual = remote->visual;
        } else {
            context.remoteVisual = {};
        }
    }

    mActiveCount = 0;
    mGlobalActionOwner.reset();
    for (const PlayerContext& context : mContexts) {
        if (!context.active) {
            continue;
        }
        ++mActiveCount;
        if (!context.remote &&
            (!mGlobalActionOwner.has_value() || context.playerId < *mGlobalActionOwner)) {
            mGlobalActionOwner = context.playerId;
        }
    }

    if (outputWidth > 0 && outputHeight > 0) {
        mLastValidFullViewport = {0, 0, outputWidth, outputHeight};
    }
    if (mActiveCount == 0) {
        return;
    }
    if (displayMode == DisplayMode::SingleScreen) {
        if (mLastValidFullViewport.width > 0 && mLastValidFullViewport.height > 0) {
            for (PlayerContext& context : mContexts) {
                if (context.active) {
                    context.viewport = mLastValidFullViewport;
                }
            }
        }
        return;
    }
    if (outputWidth <= 0 || outputHeight <= 0) {
        return;
    }

    const std::vector<Viewport> viewports =
        ComputeViewports(outputWidth, outputHeight, mActiveCount, twoPlayerLayout);
    std::size_t viewportIndex = 0;
    for (PlayerContext& context : mContexts) {
        if (context.active) {
            context.viewport = viewports[viewportIndex++];
        }
    }
}

void PlayerContextRegistry::UpdateCameras(float deltaSeconds, const CameraRigSettings& settings) {
    for (PlayerContext& context : mContexts) {
        if (!context.active) {
            continue;
        }

        const float facingYaw = std::atan2(context.player.facingX, context.player.facingZ);
        const CameraRigInput cameraInput = {
            context.input.active ? context.input.look.x : 0.0F,
            context.input.active ? context.input.look.y : 0.0F,
            context.input.active && context.input.recenterCameraPressed,
        };
        UpdateCameraRig(context.camera, context.player.position, facingYaw, cameraInput, deltaSeconds, settings);
    }
}

bool PlayerContextRegistry::BindActor(std::uint8_t playerId, std::uintptr_t actorToken) {
    PlayerContext* context = Get(playerId);
    if (context == nullptr || actorToken == 0U) {
        return false;
    }

    for (const PlayerContext& other : mContexts) {
        if (other.active && other.playerId != playerId && other.actorToken == actorToken) {
            return false;
        }
    }

    context->actorToken = actorToken;
    return true;
}

bool PlayerContextRegistry::UnbindActor(std::uint8_t playerId) {
    PlayerContext* context = Get(playerId);
    if (context == nullptr || context->actorToken == 0U) {
        return false;
    }
    context->actorToken = 0U;
    return true;
}

PlayerContext* PlayerContextRegistry::Get(std::uint8_t playerId) {
    if (playerId >= mContexts.size() || !mContexts[playerId].active) {
        return nullptr;
    }
    return &mContexts[playerId];
}

const PlayerContext* PlayerContextRegistry::Get(std::uint8_t playerId) const {
    if (playerId >= mContexts.size() || !mContexts[playerId].active) {
        return nullptr;
    }
    return &mContexts[playerId];
}

const std::array<PlayerContext, kMaxLocalPlayers>& PlayerContextRegistry::GetAll() const {
    return mContexts;
}

std::uint8_t PlayerContextRegistry::GetActiveCount() const {
    return mActiveCount;
}

std::optional<std::uint8_t> PlayerContextRegistry::GetGlobalActionOwner() const {
    return mGlobalActionOwner;
}

bool PlayerContextRegistry::CanPerformGlobalAction(std::uint8_t playerId, GlobalAction action) const {
    (void)action;
    return Get(playerId) != nullptr && mGlobalActionOwner.has_value() && playerId == *mGlobalActionOwner;
}

void PlayerContextRegistry::Reset() {
    mContexts = {};
    mLastValidFullViewport = {};
    for (std::uint8_t playerId = 0; playerId < mContexts.size(); ++playerId) {
        mContexts[playerId].playerId = playerId;
    }
    mActiveCount = 0;
    mGlobalActionOwner.reset();
}

CameraPose BuildCameraPose(const CameraRig& rig, float distance) {
    if (!std::isfinite(distance)) {
        distance = 260.0F;
    }
    distance = std::clamp(distance, 40.0F, 2000.0F);

    const float yaw = std::isfinite(rig.yaw) ? rig.yaw : 0.0F;
    const float pitch = std::isfinite(rig.pitch) ? rig.pitch : -0.16F;
    const float horizontal = std::cos(pitch);

    const Vec3 target = {
        std::isfinite(rig.focus.x) ? rig.focus.x : 0.0F,
        std::isfinite(rig.focus.y) ? rig.focus.y : 0.0F,
        std::isfinite(rig.focus.z) ? rig.focus.z : 0.0F,
    };
    const Vec3 direction = {
        std::sin(yaw) * horizontal,
        std::sin(pitch),
        std::cos(yaw) * horizontal,
    };

    return {
        {target.x - direction.x * distance, target.y - direction.y * distance,
         target.z - direction.z * distance},
        target,
        yaw,
        pitch,
        distance,
    };
}

} // namespace party
