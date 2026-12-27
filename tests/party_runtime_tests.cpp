#include "party/PartyRuntime.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>

struct MockOsContPad {
    std::uint16_t button = 0;
    std::int8_t stick_x = 0;
    std::int8_t stick_y = 0;
    std::int8_t right_stick_x = 0;
    std::int8_t right_stick_y = 0;
};

struct MockShipwrightControlDeck {
    MockOsContPad pads[4]{};
    std::uint8_t connectedPorts = 0;

    MockOsContPad* GetPads() { return pads; }
    std::uint8_t* GetControllerBits() { return &connectedPorts; }
};

int main() {
    using namespace party;

    PartyRuntime runtime;
    MockShipwrightControlDeck deck;
    deck.connectedPorts = 0x03U;
    deck.pads[0].button = 0x5000U;
    deck.pads[0].stick_x = 127;
    deck.pads[0].right_stick_x = 80;
    deck.pads[1].button = 0x1000U;
    deck.pads[1].stick_y = -127;

    const PartyFrameResult joined = runtime.Tick(deck, 1920, 1080, 1.0F / 60.0F);
    assert(joined.activePlayers == 2U);
    assert(joined.globalActionOwner == 0U);
    assert(joined.sessionEvents[0].type == SessionEventType::Joined);
    assert(joined.sessionEvents[0].playerId == 0U);
    assert(joined.sessionEvents[1].type == SessionEventType::Joined);
    assert(joined.sessionEvents[1].playerId == 1U);

    const PlayerFrameInput& player0Input = joined.playerInputs[0];
    const PlayerFrameInput& player1Input = joined.playerInputs[1];
    assert(player0Input.active && player0Input.controllerPort == 0U);
    assert(player1Input.active && player1Input.controllerPort == 1U);
    assert(player0Input.attackPressed && player0Input.attackHeld);
    assert(player0Input.menuPressed); // Port 0 keeps Start for Link's original pause menu.
    assert(!player1Input.menuPressed);
    assert(player0Input.pressedButtons == 0x5000U);
    assert(player0Input.move.x > 0.99F);
    assert(player1Input.move.y < -0.99F);

    const PlayerContext* context0 = runtime.GetContexts().Get(0U);
    const PlayerContext* context1 = runtime.GetContexts().Get(1U);
    assert(context0 != nullptr && context1 != nullptr);
    assert(context0->viewport.width == 960 && context1->viewport.width == 960);
    assert(context0->camera.initialized && context1->camera.initialized);
    assert(std::fabs(context0->camera.yaw - context1->camera.yaw) > 0.001F);

    runtime.GetContexts().Get(0U)->player.position = {-120.0F, 0.0F, 0.0F};
    runtime.GetContexts().Get(1U)->player.position = {120.0F, 0.0F, 0.0F};
    runtime.SetDisplayMode(DisplayMode::SingleScreen);
    assert(runtime.GetDisplayMode() == DisplayMode::SingleScreen);
    const PartyFrameResult shared = runtime.Tick(deck, 1920, 1080, 1.0F / 60.0F);
    assert(shared.displayMode == DisplayMode::SingleScreen);
    assert(shared.sharedCameraActive);
    assert(shared.sharedViewport.x == 0 && shared.sharedViewport.y == 0);
    assert(shared.sharedViewport.width == 1920 && shared.sharedViewport.height == 1080);
    assert(shared.sharedCameraPose.distance > 260.0F);
    assert(runtime.GetContexts().Get(0U)->viewport.width == 1920);
    assert(runtime.GetContexts().Get(1U)->viewport.width == 1920);
    assert(runtime.GetContexts().Get(0U)->viewport.height == 1080);
    assert(runtime.GetContexts().Get(1U)->viewport.height == 1080);
    assert(runtime.GetContexts().Get(0U)->input.controllerPort == 0U);
    assert(runtime.GetContexts().Get(1U)->input.controllerPort == 1U);

    const PartyFrameResult sharedMinimized = runtime.Tick(deck, 0, 0, 1.0F / 60.0F);
    assert(sharedMinimized.sharedCameraActive);
    assert(sharedMinimized.sharedViewport.width == 1920);
    assert(sharedMinimized.sharedViewport.height == 1080);
    assert(runtime.GetContexts().Get(0U)->viewport.width == 1920);
    assert(runtime.GetContexts().Get(1U)->viewport.width == 1920);

    runtime.SetDisplayMode(DisplayMode::SplitScreen);
    const PartyFrameResult splitAgain = runtime.Tick(deck, 1920, 1080, 1.0F / 60.0F);
    assert(splitAgain.displayMode == DisplayMode::SplitScreen);
    assert(!splitAgain.sharedCameraActive);
    assert(runtime.GetContexts().Get(0U)->viewport.width == 960);
    assert(runtime.GetContexts().Get(1U)->viewport.width == 960);

    const PartyFrameResult held = runtime.Tick(deck, 1920, 1080, 1.0F / 60.0F);
    assert(held.activePlayers == 2U);
    assert(held.playerInputs[0].attackHeld);
    assert(!held.playerInputs[0].attackPressed);
    assert(!held.playerInputs[0].menuPressed);
    assert(held.sessionEvents[0].type == SessionEventType::None);

    deck.connectedPorts = 0x01U;
    deck.pads[1].button = 0U;
    const PartyFrameResult onePlayer = runtime.Tick(deck, 1920, 1080, 1.0F / 60.0F);
    assert(onePlayer.activePlayers == 1U);
    assert(onePlayer.sessionEvents[1].type == SessionEventType::Left);
    assert(runtime.GetContexts().Get(1U) == nullptr);
    assert(runtime.GetContexts().Get(0U) != nullptr);
    assert(onePlayer.globalActionOwner == 0U);
    assert(runtime.GetContexts().Get(0U)->viewport.width == 1920);

    const Viewport previousViewport = runtime.GetContexts().Get(0U)->viewport;
    deck.pads[0].right_stick_x = 0;
    const PartyFrameResult minimized = runtime.Tick(deck, 0, 0, 1.0F / 60.0F);
    assert(minimized.activePlayers == 1U);
    assert(runtime.GetContexts().Get(0U)->viewport.width == previousViewport.width);
    assert(runtime.GetContexts().Get(0U)->viewport.height == previousViewport.height);

    runtime.Reset();
    assert(runtime.GetSession().GetPlayerCount() == 0U);
    assert(runtime.GetContexts().GetActiveCount() == 0U);
    assert(!runtime.GetContexts().GetGlobalActionOwner().has_value());

    deck.connectedPorts = 0x01U;
    deck.pads[0].button = 0x1000U;
    const PartyFrameResult restarted = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(restarted.activePlayers == 1U);
    assert(restarted.sessionEvents[0].type == SessionEventType::Joined);

    // Verify that per-controller interaction buttons drive the real runtime.
    runtime.Reset();
    deck.connectedPorts = 0x03U;
    deck.pads[0].button = 0U;
    deck.pads[1].button = 0x1000U;
    const PartyFrameResult interactionJoin = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(interactionJoin.activePlayers == 2U);

    PlayerContext* carrier = runtime.GetContexts().Get(0U);
    PlayerContext* passenger = runtime.GetContexts().Get(1U);
    assert(carrier != nullptr && passenger != nullptr);
    carrier->player.position = {0.0F, 0.0F, 0.0F};
    carrier->player.facingX = 0.0F;
    carrier->player.facingZ = 1.0F;
    passenger->player.position = {32.0F, 0.0F, 0.0F};

    deck.pads[0].button = 0x0020U; // Default grab binding.
    const PartyFrameResult grabbed = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(grabbed.playerInputs[0].grabPressed);
    carrier = runtime.GetContexts().Get(0U);
    passenger = runtime.GetContexts().Get(1U);
    assert(carrier != nullptr && passenger != nullptr);
    assert(carrier->player.carrying == 1U);
    assert(passenger->player.motion == PlayerMotion::Carried);
    assert(passenger->player.carriedBy == 0U);
    assert(std::fabs(passenger->player.position.y - 40.0F) < 0.0001F);

    deck.pads[0].button = 0x0010U; // Default toss binding.
    const PartyFrameResult tossed = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(tossed.playerInputs[0].tossPressed);
    carrier = runtime.GetContexts().Get(0U);
    passenger = runtime.GetContexts().Get(1U);
    assert(carrier != nullptr && passenger != nullptr);
    assert(!carrier->player.carrying.has_value());
    assert(passenger->player.motion == PlayerMotion::Airborne);
    assert(!passenger->player.carriedBy.has_value());
    assert(std::fabs(passenger->player.velocity.z - 420.0F) < 0.0001F);
    assert(std::fabs(passenger->player.velocity.y - 720.0F) < 0.0001F);

    // A secondary player can also carry and toss the original Link.
    runtime.Reset();
    deck.connectedPorts = 0x03U;
    deck.pads[0].button = 0U;
    deck.pads[1].button = 0x1000U;
    const PartyFrameResult linkPassengerJoin = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(linkPassengerJoin.activePlayers == 2U);
    PlayerContext* linkContext = runtime.GetContexts().Get(0U);
    PlayerContext* secondaryCarrier = runtime.GetContexts().Get(1U);
    assert(linkContext != nullptr && secondaryCarrier != nullptr);
    linkContext->player.position = {24.0F, 0.0F, 0.0F};
    secondaryCarrier->player.position = {0.0F, 0.0F, 0.0F};
    secondaryCarrier->player.facingX = 1.0F;
    secondaryCarrier->player.facingZ = 0.0F;
    deck.pads[1].button = 0x1020U;
    const PartyFrameResult linkGrabbed = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(linkGrabbed.playerInputs[1].grabPressed);
    linkContext = runtime.GetContexts().Get(0U);
    secondaryCarrier = runtime.GetContexts().Get(1U);
    assert(linkContext != nullptr && secondaryCarrier != nullptr);
    assert(secondaryCarrier->player.carrying == 0U);
    assert(linkContext->player.motion == PlayerMotion::Carried);
    assert(linkContext->player.carriedBy == 1U);
    assert(std::fabs(linkContext->player.position.y - 40.0F) < 0.0001F);
    assert(linkContext->player.position.x > 20.0F);

    deck.pads[1].button = 0x1010U;
    const PartyFrameResult linkTossed = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(linkTossed.playerInputs[1].tossPressed);
    linkContext = runtime.GetContexts().Get(0U);
    secondaryCarrier = runtime.GetContexts().Get(1U);
    assert(linkContext != nullptr && secondaryCarrier != nullptr);
    assert(!secondaryCarrier->player.carrying.has_value());
    assert(linkContext->player.motion == PlayerMotion::Airborne);
    assert(!linkContext->player.carriedBy.has_value());
    assert(std::fabs(linkContext->player.velocity.x - 420.0F) < 0.0001F);
    assert(std::fabs(linkContext->player.velocity.y - 720.0F) < 0.0001F);

    // The runtime chooses the nearest eligible secondary player.
    runtime.Reset();
    deck.connectedPorts = 0x07U;
    deck.pads[0].button = 0U;
    deck.pads[1].button = 0x1000U;
    deck.pads[2].button = 0x1000U;
    const PartyFrameResult threeJoined = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(threeJoined.activePlayers == 3U);
    runtime.GetContexts().Get(0U)->player.position = {0.0F, 0.0F, 0.0F};
    runtime.GetContexts().Get(1U)->player.position = {60.0F, 0.0F, 0.0F};
    // Player 2 is horizontally closer but stands on a separate floor.
    runtime.GetContexts().Get(2U)->player.position = {25.0F, 90.0F, 0.0F};
    deck.pads[0].button = 0x0020U;
    const PartyFrameResult nearestGrab = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(nearestGrab.playerInputs[0].grabPressed);
    assert(runtime.GetContexts().Get(0U)->player.carrying == 1U);
    assert(runtime.GetContexts().Get(1U)->player.carriedBy == 0U);
    assert(runtime.GetContexts().Get(2U)->player.motion == PlayerMotion::Free);

    // Disconnecting the passenger clears the carrier's stale target ID.
    deck.connectedPorts = 0x05U;
    deck.pads[0].button = 0U;
    deck.pads[1].button = 0U;
    const PartyFrameResult passengerLeft = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(passengerLeft.activePlayers == 2U);
    assert(runtime.GetContexts().Get(1U) == nullptr);
    assert(runtime.GetContexts().Get(2U) != nullptr);
    assert(!runtime.GetContexts().Get(0U)->player.carrying.has_value());

    // Secondary players may carry each other; disconnecting the carrier
    // releases the remaining passenger rather than leaving it stuck.
    runtime.Reset();
    deck.connectedPorts = 0x06U;
    deck.pads[1].button = 0x1000U;
    deck.pads[2].button = 0x1000U;
    const PartyFrameResult secondaryPair = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(secondaryPair.activePlayers == 2U);
    runtime.GetContexts().Get(1U)->player.position = {0.0F, 0.0F, 0.0F};
    runtime.GetContexts().Get(2U)->player.position = {20.0F, 0.0F, 0.0F};
    deck.pads[1].button = 0x1020U;
    const PartyFrameResult secondaryGrab = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(secondaryGrab.playerInputs[1].grabPressed);
    assert(runtime.GetContexts().Get(1U)->player.carrying == 2U);
    assert(runtime.GetContexts().Get(2U)->player.motion == PlayerMotion::Carried);

    deck.connectedPorts = 0x04U;
    deck.pads[1].button = 0U;
    const PartyFrameResult carrierLeft = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(carrierLeft.activePlayers == 1U);
    assert(runtime.GetContexts().Get(1U) == nullptr);
    assert(runtime.GetContexts().Get(2U)->player.motion == PlayerMotion::Free);
    assert(!runtime.GetContexts().Get(2U)->player.carriedBy.has_value());

    // Online snapshots merge into the same player-context registry while
    // the three secondary local controller ports are reserved for remote peers.
    runtime.Reset();
    assert(runtime.GetOnlineSession().OpenRoom("TEST-ROOM", 100U, 0U) == OnlineSessionResult::Success);
    assert(runtime.GetOnlineSession().RegisterRemotePlayer(1U, 200U) == OnlineSessionResult::Success);

    OnlinePlayerSnapshot remoteSnapshot{};
    remoteSnapshot.peerId = 200U;
    remoteSnapshot.playerId = 1U;
    remoteSnapshot.sequence = 1U;
    remoteSnapshot.sceneId = 7U;
    remoteSnapshot.roomId = 2;
    remoteSnapshot.player.position = {25.0F, 10.0F, 40.0F};
    remoteSnapshot.player.facingZ = 1.0F;
    remoteSnapshot.hasVisualState = true;
    remoteSnapshot.visual.linkAge = 1U;
    remoteSnapshot.visual.jointTable[0] = {10, 20, 30};
    remoteSnapshot.visual.modelGroup = 3U;
    assert(runtime.GetOnlineSession().ApplyRemoteSnapshot(remoteSnapshot, 1000U) ==
           OnlineSessionResult::Success);

    deck.connectedPorts = 0x0FU;
    deck.pads[0].button = 0U;
    deck.pads[1].button = 0x1000U;
    deck.pads[2].button = 0x1000U;
    deck.pads[3].button = 0x1000U;
    const PartyFrameResult onlineFrame = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(onlineFrame.activePlayers == 2U);
    assert(runtime.GetSession().GetPlayerCount() == 1U);
    const PlayerContext* remoteContext = runtime.GetContexts().Get(1U);
    assert(remoteContext != nullptr && remoteContext->remote);
    assert(remoteContext->player.position.x == 25.0F);
    assert(remoteContext->player.position.y == 10.0F);
    assert(remoteContext->controllerPort == 0xFFU);
    assert(remoteContext->hasRemoteVisual);
    assert(remoteContext->remoteVisual.jointTable[0].z == 30);
    assert(remoteContext->remoteVisual.modelGroup == 3U);
    assert(remoteContext->camera.initialized);
    assert(runtime.GetContexts().BindActor(1U, 0x1234U));

    // Remote contexts retain their camera and actor binding across subsequent frames.
    const PartyFrameResult onlineFrameAgain = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(onlineFrameAgain.activePlayers == 2U);
    remoteContext = runtime.GetContexts().Get(1U);
    assert(remoteContext != nullptr && remoteContext->remote);
    assert(remoteContext->camera.initialized);
    assert(remoteContext->actorToken == 0x1234U);

    // Removing an online peer must clear its remote context without resetting
    // the local Link context or relying on a full PartyRuntime reset.
    deck.connectedPorts = 0x01U;
    assert(runtime.GetOnlineSession().RemoveRemotePlayer(1U, 200U));
    const PartyFrameResult afterRemoteDisconnect = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(afterRemoteDisconnect.activePlayers == 1U);
    assert(runtime.GetContexts().Get(0U) != nullptr);
    assert(runtime.GetContexts().Get(1U) == nullptr);

    runtime.Reset();
    assert(!runtime.GetOnlineSession().IsInRoom());
    assert(runtime.GetContexts().GetActiveCount() == 0U);

    // Online controls are reserved while connecting, before the relay session
    // is opened, preventing local players from briefly joining the same slots.
    runtime.SetOnlineControlsReserved(true);
    assert(runtime.AreOnlineControlsReserved());
    deck.connectedPorts = 0x0FU;
    deck.pads[0].button = 0U;
    deck.pads[1].button = 0x1000U;
    deck.pads[2].button = 0x1000U;
    deck.pads[3].button = 0x1000U;
    const PartyFrameResult onlineConnecting = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(onlineConnecting.activePlayers == 1U);
    assert(runtime.GetSession().GetPlayerCount() == 1U);
    assert(runtime.GetContexts().Get(1U) == nullptr);
    assert(runtime.GetContexts().Get(2U) == nullptr);
    assert(runtime.GetContexts().Get(3U) == nullptr);

    runtime.SetOnlineControlsReserved(false);
    deck.pads[1].button = 0U;
    deck.pads[2].button = 0U;
    deck.pads[3].button = 0U;
    runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    deck.pads[1].button = 0x1000U;
    deck.pads[2].button = 0x1000U;
    deck.pads[3].button = 0x1000U;
    const PartyFrameResult localFourPlayer = runtime.Tick(deck, 1280, 720, 1.0F / 60.0F);
    assert(localFourPlayer.activePlayers == 4U);
    assert(runtime.GetSession().GetPlayerCount() == 4U);
    runtime.Reset();
    assert(!runtime.AreOnlineControlsReserved());

    return 0;
}
