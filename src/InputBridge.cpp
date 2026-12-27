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
