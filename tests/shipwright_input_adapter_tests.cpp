#include "party/ShipwrightInputAdapter.hpp"

#include <cassert>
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

    ShipwrightInputAdapter adapter;
    MockShipwrightControlDeck deck;
    deck.connectedPorts = 0x05U;
    deck.pads[0].button = 0x8000U;
    deck.pads[0].stick_x = 127;
    deck.pads[2].button = 0x4000U;
    deck.pads[2].right_stick_y = -128;
    deck.pads[3].button = 0x1000U; // Must be ignored: port 3 is disconnected.

    const ControllerPadArray first = adapter.Sample(deck);
    assert(first[0].connected && first[2].connected);
    assert(!first[1].connected && !first[3].connected);
    assert(first[0].heldButtons == 0x8000U && first[0].pressedButtons == 0x8000U);
    assert(first[2].heldButtons == 0x4000U && first[2].pressedButtons == 0x4000U);
    assert(first[0].leftStickX == 127 && first[2].rightStickY == -128);

    const ControllerPadArray held = adapter.Sample(deck);
    assert(held[0].heldButtons == 0x8000U && held[0].pressedButtons == 0U);
    assert(held[2].heldButtons == 0x4000U && held[2].pressedButtons == 0U);

    // A disconnected port loses its edge history, so reconnecting while a
    // button remains down is treated as a fresh press for the new connection.
    deck.connectedPorts = 0x01U;
    const ControllerPadArray disconnected = adapter.Sample(deck);
    assert(disconnected[0].connected && !disconnected[2].connected);

    deck.connectedPorts = 0x05U;
    const ControllerPadArray reconnected = adapter.Sample(deck);
    assert(reconnected[2].connected);
    assert(reconnected[2].pressedButtons == reconnected[2].heldButtons);

    // A missing controller-bit pointer is treated as no connected controllers.
    const ControllerPadArray noMask = adapter.Sample(deck.pads, 4U, nullptr);
    for (const RawPadState& pad : noMask) {
        assert(!pad.connected);
        assert(pad.heldButtons == 0U && pad.pressedButtons == 0U);
    }

    // A short pad buffer cannot be read past its end, even if the mask has
    // higher ports set.
    const ControllerPadArray shortBuffer = adapter.Sample(deck.pads, 2U, &deck.connectedPorts);
    assert(shortBuffer[0].connected);
    assert(!shortBuffer[1].connected && !shortBuffer[2].connected && !shortBuffer[3].connected);

    adapter.Reset();
    const ControllerPadArray afterReset = adapter.Sample(deck);
    assert(afterReset[0].pressedButtons == afterReset[0].heldButtons);
    assert(afterReset[2].pressedButtons == afterReset[2].heldButtons);

    return 0;
}
