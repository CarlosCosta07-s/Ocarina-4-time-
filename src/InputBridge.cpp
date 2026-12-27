#include "party/InputBridge.hpp"

namespace party {
namespace {

bool IsPressed(std::uint32_t buttons, std::uint32_t mask) {
    return mask != 0U && (buttons & mask) != 0U;
}

} // namespace

float NormalizeAxis(std::int8_t value) {
    if (value < 0) {
        return static_cast<float>(value) / 128.0F;
    }
    return static_cast<float>(value) / 127.0F;
}

SessionEventArray UpdateLocalSession(LocalSession& session, ControllerPadArray& pads,
                                     std::uint32_t joinButtonMask) {
    SessionEventArray events{};
    const auto currentPlayers = session.GetPlayers();

    for (const LocalPlayerSlot& player : currentPlayers) {
        if (!player.active) {
            continue;
        }

        const std::uint8_t port = player.controllerPort;
        if (port >= pads.size()) {
            session.LeavePlayer(player.playerId);
            continue;
        }

        if (!pads[port].connected) {
            events[port] = {SessionEventType::Left, JoinResult::Joined, player.playerId, port};
            session.LeavePlayer(player.playerId);
        }
    }

    // Port 0 is always the native Link controller in Shipwright. Register it
    // as player 0 as soon as it is connected, but preserve Start for the
    // original pause menu.
    if (pads[0].connected && !session.FindPlayerForControllerPort(0U).has_value()) {
        const JoinResult result = session.JoinControllerPort(0U);
        if (result == JoinResult::Joined) {
            events[0] = {SessionEventType::Joined, result, 0U, 0U};
        }
    }

    // Secondary ports join explicitly with Start. Their player IDs are fixed
    // to their physical port numbers; unused lower ports remain empty.
    for (std::uint8_t port = 1; port < kMaxControllerPorts; ++port) {
        RawPadState& pad = pads[port];
        if (!pad.connected || session.FindPlayerForControllerPort(port).has_value() ||
            joinButtonMask == 0U || (pad.pressedButtons & joinButtonMask) == 0U) {
            continue;
        }

        const JoinResult result = session.JoinControllerPort(port);
        if (result == JoinResult::Joined) {
            events[port] = {SessionEventType::Joined, result, port, port};
            pad.pressedButtons &= ~joinButtonMask;
        } else {
            events[port] = {SessionEventType::JoinRejected, result, port, port};
        }
    }

    return events;
}

PlayerInputArray ReadPlayerInputs(const LocalSession& session, const ControllerPadArray& pads,
                                  const PlayerInputSettings& settings) {
    PlayerInputArray result{};

    for (const LocalPlayerSlot& slot : session.GetPlayers()) {
        if (!slot.active || slot.playerId >= result.size() || slot.controllerPort >= pads.size()) {
            continue;
        }

        const RawPadState& pad = pads[slot.controllerPort];
        if (!pad.connected) {
            continue;
        }

        PlayerFrameInput& input = result[slot.playerId];
        input.active = true;
        input.playerId = slot.playerId;
        input.controllerPort = slot.controllerPort;
        input.move = NormalizeStick(NormalizeAxis(pad.leftStickX), NormalizeAxis(pad.leftStickY),
                                    settings.moveDeadzone);
        input.look = NormalizeStick(NormalizeAxis(pad.rightStickX), NormalizeAxis(pad.rightStickY),
                                    settings.lookDeadzone);
        input.heldButtons = pad.heldButtons;
        input.pressedButtons = pad.pressedButtons;

        const InputBindings& bindings = settings.bindings;
        input.interactPressed = IsPressed(pad.pressedButtons, bindings.interact);
        input.attackPressed = IsPressed(pad.pressedButtons, bindings.attack);
        input.attackHeld = IsPressed(pad.heldButtons, bindings.attack);
        input.lockOnHeld = IsPressed(pad.heldButtons, bindings.lockOn);
        input.grabPressed = IsPressed(pad.pressedButtons, bindings.grab);
        input.tossPressed = IsPressed(pad.pressedButtons, bindings.toss);
        input.itemPrimaryPressed = IsPressed(pad.pressedButtons, bindings.itemPrimary);
        input.itemSecondaryPressed = IsPressed(pad.pressedButtons, bindings.itemSecondary);
        input.menuPressed = IsPressed(pad.pressedButtons, bindings.menu);
        input.recenterCameraPressed = IsPressed(pad.pressedButtons, bindings.recenterCamera);
    }

    return result;
}

} // namespace party
