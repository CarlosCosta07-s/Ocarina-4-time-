#pragma once

#include "party/OnlineSession.hpp"
#include "party/PlayerContext.hpp"
#include "party/ShipwrightInputAdapter.hpp"

namespace party {

struct PartyFrameResult {
    SessionEventArray sessionEvents{};
    PlayerInputArray playerInputs{};
    std::uint8_t activePlayers = 0;
    std::optional<std::uint8_t> globalActionOwner{};
    DisplayMode displayMode = DisplayMode::SplitScreen;
    bool sharedCameraActive = false;
    Viewport sharedViewport{};
    CameraPose sharedCameraPose{};
};

class PartyRuntime {
  public:
    template <typename ControlDeckType>
    PartyFrameResult Tick(ControlDeckType& controlDeck, int outputWidth, int outputHeight,
                          float deltaSeconds, const PlayerInputSettings& inputSettings = {},
                          const CameraRigSettings& cameraSettings = {},
                          TwoPlayerLayout twoPlayerLayout = TwoPlayerLayout::SideBySide) {
        ControllerPadArray pads = mInputAdapter.Sample(controlDeck);
        return TickPads(pads, outputWidth, outputHeight, deltaSeconds, inputSettings, cameraSettings,
                        twoPlayerLayout);
    }

    PartyFrameResult TickPads(ControllerPadArray pads, int outputWidth, int outputHeight,
                              float deltaSeconds, const PlayerInputSettings& inputSettings = {},
                              const CameraRigSettings& cameraSettings = {},
                              TwoPlayerLayout twoPlayerLayout = TwoPlayerLayout::SideBySide);

    LocalSession& GetSession();
    const LocalSession& GetSession() const;
    PlayerContextRegistry& GetContexts();
    const PlayerContextRegistry& GetContexts() const;
    OnlineSession& GetOnlineSession();
    const OnlineSession& GetOnlineSession() const;

    void SetDisplayMode(DisplayMode mode);
    DisplayMode GetDisplayMode() const;
    void SetOnlineControlsReserved(bool reserved);
    bool AreOnlineControlsReserved() const;
    const CameraRig& GetSharedCameraRig() const;
    CameraPose GetSharedCameraPose() const;

    void Reset();

  private:
    void UpdateSharedCamera(float deltaSeconds, const CameraRigSettings& settings);

    ShipwrightInputAdapter mInputAdapter{};
    LocalSession mSession{};
    OnlineSession mOnlineSession{};
    PlayerContextRegistry mContexts{};
    DisplayMode mDisplayMode = DisplayMode::SplitScreen;
    bool mOnlineControlsReserved = false;
    CameraRig mSharedCamera{};
    float mSharedCameraDistance = 260.0F;
    Viewport mLastValidFullViewport{};
};

} // namespace party
