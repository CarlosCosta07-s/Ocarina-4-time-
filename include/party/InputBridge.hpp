#pragma once

#include "party/LocalSession.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace party {

struct RawPadState {
    std::uint32_t heldButtons = 0;
    std::uint32_t pressedButtons = 0;
    std::int8_t leftStickX = 0;
    std::int8_t leftStickY = 0;
    std::int8_t rightStickX = 0;
    std::int8_t rightStickY = 0;
    bool connected = false;
};

struct InputBindings {
    std::uint32_t interact = 0x00008000U;      // A
    std::uint32_t attack = 0x00004000U;        // B
    std::uint32_t lockOn = 0x00002000U;        // Z
    std::uint32_t grab = 0x00000020U;          // L, party mode only
    std::uint32_t toss = 0x00000010U;          // R, party mode only
    std::uint32_t itemPrimary = 0x00000008U;   // C-Up
    std::uint32_t itemSecondary = 0x00000004U; // C-Down
    std::uint32_t menu = 0x00001000U;          // Start
    // Disabled by default: the upstream N64 pad layout does not guarantee a
    // logical right-stick-click bit in OSContPad::button.
    std::uint32_t recenterCamera = 0U;
};

struct PlayerInputSettings {
    float moveDeadzone = 0.12F;
    float lookDeadzone = 0.12F;
    InputBindings bindings{};
};

struct PlayerFrameInput {
    bool active = false;
    std::uint8_t playerId = 0;
    std::uint8_t controllerPort = 0;
    StickInput move{};
    StickInput look{};
    std::uint32_t heldButtons = 0;
    std::uint32_t pressedButtons = 0;
    bool interactPressed = false;
    bool attackPressed = false;
    bool attackHeld = false;
    bool lockOnHeld = false;
    bool grabPressed = false;
    bool tossPressed = false;
    bool itemPrimaryPressed = false;
    bool itemSecondaryPressed = false;
    bool menuPressed = false;
    bool recenterCameraPressed = false;
};

using ControllerPadArray = std::array<RawPadState, kMaxControllerPorts>;
using PlayerInputArray = std::array<PlayerFrameInput, kMaxLocalPlayers>;

// Samples the OSContPad-compatible fields exposed by Shipwright's LUS::ControlDeck.
// pressedButtons is calculated from the previous sample for each physical port.
class PadInputSampler {
  public:
    template <typename PadType>
    ControllerPadArray Sample(const PadType* pads, std::size_t padCount, std::uint8_t connectedMask) {
        ControllerPadArray result{};
        for (std::size_t port = 0; port < kMaxControllerPorts; ++port) {
            const bool available = pads != nullptr && port < padCount &&
                                   (connectedMask & static_cast<std::uint8_t>(1U << port)) != 0U;
            if (!available) {
                mPreviousButtons[port] = 0U;
                continue;
            }

            RawPadState& snapshot = result[port];
            snapshot.connected = true;
            snapshot.heldButtons = static_cast<std::uint32_t>(pads[port].button);
            snapshot.pressedButtons = snapshot.heldButtons & ~mPreviousButtons[port];
            snapshot.leftStickX = static_cast<std::int8_t>(pads[port].stick_x);
            snapshot.leftStickY = static_cast<std::int8_t>(pads[port].stick_y);
            snapshot.rightStickX = static_cast<std::int8_t>(pads[port].right_stick_x);
            snapshot.rightStickY = static_cast<std::int8_t>(pads[port].right_stick_y);
            mPreviousButtons[port] = snapshot.heldButtons;
        }
        return result;
    }

    void Reset() { mPreviousButtons.fill(0U); }

  private:
    std::array<std::uint32_t, kMaxControllerPorts> mPreviousButtons{};
};

struct PlayerInputSettings;
using PlayerInputArray = std::array<PlayerFrameInput, kMaxLocalPlayers>;

float NormalizeAxis(std::int8_t value);
PlayerInputArray ReadPlayerInputs(const LocalSession& session, const ControllerPadArray& pads,
                                  const PlayerInputSettings& settings = {});

} // namespace party
