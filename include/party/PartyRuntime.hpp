#pragma once

#include "party/PlayerContext.hpp"
#include "party/ShipwrightInputAdapter.hpp"

namespace party {

struct PartyFrameResult {
    SessionEventArray sessionEvents{};
    PlayerInputArray playerInputs{};
    std::uint8_t activePlayers = 0;
    std::optional<std::uint8_t> globalActionOwner{};
};

// Owns the stateful local input/session/context pipeline. Call Tick exactly once
// per game frame and keep this object alive for the lifetime of the local session.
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

    void Reset();

  private:
    ShipwrightInputAdapter mInputAdapter{};
    LocalSession mSession{};
    PlayerContextRegistry mContexts{};
};

} // namespace party
