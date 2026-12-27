#include "PartyRuntimeBridge.hpp"

#include "CoopAvatarActor.hpp"
#include "party/PartyRuntime.hpp"

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ShipInit.hpp"

#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/controller/controldeck/ControlDeck.h>
#include <ship/Context.h>
#include <ship/window/Window.h>

#include <memory>

extern "C" {
#include "variables.h"
extern PlayState* gPlayState;
}

namespace Ocarina4Time {
namespace {

#define CVAR_PARTY_ENABLED CVAR_ENHANCEMENT("Ocarina4TimeEnabled")
#define CVAR_PARTY_DISPLAY_MODE CVAR_ENHANCEMENT("Ocarina4TimeDisplayMode")

party::PartyRuntime sPartyRuntime{};
bool sWasEnabled = false;

void ResetAndRemoveAvatars() {
    sPartyRuntime.Reset();
    if (gPlayState != nullptr) {
        CoopAvatarActor_Sync(gPlayState, sPartyRuntime);
    }
}

void TickPartyRuntime() {
    const bool enabled = CVarGetInteger(CVAR_PARTY_ENABLED, 0) != 0;
    if (!enabled) {
        if (sWasEnabled) {
            ResetAndRemoveAvatars();
        }
        sWasEnabled = false;
        return;
    }

    sWasEnabled = true;

    if (!GameInteractor::IsSaveLoaded()) {
        ResetAndRemoveAvatars();
        return;
    }

    Ship::Context* context = Ship::Context::GetRawInstance();
    if (context == nullptr) {
        ResetAndRemoveAvatars();
        return;
    }

    const auto baseControlDeck = context->GetControlDeck();
    const auto controlDeck = std::dynamic_pointer_cast<LUS::ControlDeck>(baseControlDeck);
    if (controlDeck == nullptr) {
        ResetAndRemoveAvatars();
        return;
    }

    const auto window = context->GetWindow();
    const int outputWidth = window != nullptr ? static_cast<int>(window->GetWidth()) : 0;
    const int outputHeight = window != nullptr ? static_cast<int>(window->GetHeight()) : 0;

    const bool singleScreen = CVarGetInteger(CVAR_PARTY_DISPLAY_MODE, 0) != 0;
    sPartyRuntime.SetDisplayMode(singleScreen ? party::DisplayMode::SingleScreen
                                               : party::DisplayMode::SplitScreen);

    // Publish world-space actor positions first; the runtime uses those positions
    // to select nearby players for grab/carry/toss actions.
    CoopAvatarActor_Sync(gPlayState, sPartyRuntime);

    // The game update is frame-based; 60 Hz is the native simulation baseline.
    // This hook runs at the end of the current game update, so secondary-player
    // input is consumed by the next actor update (at most one frame later).
    sPartyRuntime.Tick(*controlDeck, outputWidth, outputHeight, 1.0F / 60.0F);
    CoopAvatarActor_Sync(gPlayState, sPartyRuntime);
}

void RegisterHooks() {
    COND_HOOK(OnGameFrameUpdate, true, []() { TickPartyRuntime(); });
}

} // namespace

void RegisterPartyRuntimeBridge() {
    RegisterHooks();
}

} // namespace Ocarina4Time

static RegisterShipInitFunc sPartyRuntimeBridgeInit(
    Ocarina4Time::RegisterPartyRuntimeBridge,
    {CVAR_PARTY_ENABLED, CVAR_PARTY_DISPLAY_MODE});
