#include "party/InputBridge.hpp"

#include <cassert>
#include <cmath>

struct MockOsContPad {
    unsigned int button = 0;
    int stick_x = 0;
    int stick_y = 0;
    int right_stick_x = 0;
    int right_stick_y = 0;
};

int main() {
    using namespace party;

    LocalSession session;
    assert(session.JoinControllerPort(2) == JoinResult::Joined);
    assert(session.JoinControllerPort(0) == JoinResult::Joined);

    MockOsContPad physicalPads[4]{};
    physicalPads[2].button = 0x00004000U | 0x00002000U;
    physicalPads[2].stick_x = 127;
    physicalPads[2].right_stick_y = -128;
    physicalPads[0].button = 0x00004000U;
    physicalPads[0].stick_y = 127;
    physicalPads[0].right_stick_x = 127;

    PadInputSampler sampler;
    const ControllerPadArray firstSample = sampler.Sample(physicalPads, 4, 0x05U);
    assert(firstSample[2].connected && firstSample[0].connected);
    assert(!firstSample[1].connected && !firstSample[3].connected);
    assert(firstSample[2].pressedButtons == firstSample[2].heldButtons);

    const ControllerPadArray secondSample = sampler.Sample(physicalPads, 4, 0x05U);
    assert(secondSample[2].pressedButtons == 0U);
    assert(secondSample[2].heldButtons == firstSample[2].heldButtons);

    physicalPads[2].button = 0x00008000U | 0x00000020U;
    physicalPads[0].button |= 0x00000010U | 0x00001000U;
    const ControllerPadArray thirdSample = sampler.Sample(physicalPads, 4, 0x05U);
    const PlayerInputArray inputs = ReadPlayerInputs(session, thirdSample);
    assert(inputs[0].active && inputs[0].controllerPort == 2);
    assert(inputs[1].active && inputs[1].controllerPort == 0);
    assert(!inputs[2].active && !inputs[3].active);

    assert(std::fabs(inputs[0].move.x - 1.0F) < 0.0001F);
    assert(std::fabs(inputs[0].look.y + 1.0F) < 0.0001F);
    assert(inputs[0].interactPressed);
    assert(!inputs[0].attackHeld && !inputs[0].attackPressed);
    assert(inputs[0].grabPressed && !inputs[0].tossPressed);

    assert(std::fabs(inputs[1].move.y - 1.0F) < 0.0001F);
    assert(std::fabs(inputs[1].look.x - 1.0F) < 0.0001F);
    assert(inputs[1].attackHeld && !inputs[1].attackPressed);
    assert(inputs[1].tossPressed && inputs[1].menuPressed);

    physicalPads[2].button = 0U;
    const ControllerPadArray released = sampler.Sample(physicalPads, 4, 0x01U);
    assert(!released[2].connected && released[0].connected);
    const ControllerPadArray reconnected = sampler.Sample(physicalPads, 4, 0x05U);
    assert(reconnected[2].connected && reconnected[2].pressedButtons == 0U);

    PlayerInputSettings custom;
    custom.bindings.interact = 0x00000100U;
    custom.bindings.grab = 0U;
    physicalPads[2].button = 0x00000100U | 0x00000020U;
    const ControllerPadArray customPads = sampler.Sample(physicalPads, 4, 0x05U);
    const PlayerInputArray remapped = ReadPlayerInputs(session, customPads, custom);
    assert(remapped[0].interactPressed && !remapped[0].grabPressed);

    assert(NormalizeAxis(-128) == -1.0F);
    assert(NormalizeAxis(127) == 1.0F);
    assert(NormalizeAxis(0) == 0.0F);

    sampler.Reset();
    const ControllerPadArray resetSample = sampler.Sample(physicalPads, 4, 0x05U);
    assert(resetSample[2].pressedButtons == resetSample[2].heldButtons);

    return 0;
}
