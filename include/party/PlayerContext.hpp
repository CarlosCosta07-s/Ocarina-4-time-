#pragma once

#include "party/CameraRig.hpp"
#include "party/InputBridge.hpp"
#include "party/SplitScreen.hpp"
#include "party/Types.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace party {

enum class GlobalAction : std::uint8_t {
    Pause,
    Dialogue,
    Cutscene,
    SceneTransition,
    Save,
};

struct PlayerContext {
    bool active = false;
    std::uint8_t playerId = 0;
    std::uint8_t controllerPort = 0;
    std::uintptr_t actorToken = 0;
    PlayerState player{};
    PlayerFrameInput input{};
    CameraRig camera{};
    Viewport viewport{};
};

class PlayerContextRegistry {
  public:
    void Sync(const LocalSession& session, const PlayerInputArray& inputs, int outputWidth,
              int outputHeight, TwoPlayerLayout twoPlayerLayout = TwoPlayerLayout::SideBySide);
    void UpdateCameras(float deltaSeconds, const CameraRigSettings& settings = {});

    bool BindActor(std::uint8_t playerId, std::uintptr_t actorToken);
    bool UnbindActor(std::uint8_t playerId);

    PlayerContext* Get(std::uint8_t playerId);
    const PlayerContext* Get(std::uint8_t playerId) const;
    const std::array<PlayerContext, kMaxLocalPlayers>& GetAll() const;

    std::uint8_t GetActiveCount() const;
    std::optional<std::uint8_t> GetGlobalActionOwner() const;
    bool CanPerformGlobalAction(std::uint8_t playerId, GlobalAction action) const;

    void Reset();

  private:
    std::array<PlayerContext, kMaxLocalPlayers> mContexts{};
    std::uint8_t mActiveCount = 0;
    std::optional<std::uint8_t> mGlobalActionOwner{};
};

struct CameraPose {
    Vec3 position{};
    Vec3 target{};
    float yaw = 0.0F;
    float pitch = 0.0F;
    float distance = 260.0F;
};

// Converts the independent camera rig into a world-space position/target pair.
// The game renderer must still apply this pose to a real Shipwright Camera.
CameraPose BuildCameraPose(const CameraRig& rig, float distance = 260.0F);

} // namespace party
