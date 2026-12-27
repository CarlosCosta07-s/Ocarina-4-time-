#include "party/PartyRuntime.hpp"

namespace party {

PartyFrameResult PartyRuntime::TickPads(ControllerPadArray pads, int outputWidth, int outputHeight,
                                        float deltaSeconds, const PlayerInputSettings& inputSettings,
                                        const CameraRigSettings& cameraSettings,
                                        TwoPlayerLayout twoPlayerLayout) {
    PartyFrameResult result{};
    result.sessionEvents = UpdateLocalSession(mSession, pads);
    result.playerInputs = ReadPlayerInputs(mSession, pads, inputSettings);
    mContexts.Sync(mSession, result.playerInputs, outputWidth, outputHeight, twoPlayerLayout);
    mContexts.UpdateCameras(deltaSeconds, cameraSettings);
    result.activePlayers = mContexts.GetActiveCount();
    result.globalActionOwner = mContexts.GetGlobalActionOwner();
    return result;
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

void PartyRuntime::Reset() {
    mInputAdapter.Reset();
    mSession.Reset();
    mContexts.Reset();
}

} // namespace party
