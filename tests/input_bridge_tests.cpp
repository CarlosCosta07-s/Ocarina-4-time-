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
    MockOsContPad physicalPads[4]{};
    physicalPads[2].button = 0x00001000U | 0x00004000U | 0x00002000U;
    physicalPads[2].stick_x = 127;
    physicalPads[2].right_stick_y = -128;
    physicalPads[0].button = 0x00001000U | 0x00004000U;
    physicalPads[0].stick_y = 127;
    physicalPads[0].right_stick_x = 127;

    PadInputSampler sampler;
    ControllerPadArray firstSample = sampler.Sample(physicalPads, 4, 0x05U);
    assert(firstSample[2].connected && firstSample[0].connected);
    assert(!firstSample[1].connected && !firstSample[3].connected);
    assert(firstSample[2].pressedButtons == firstSample[2].heldButtons);

    const SessionEventArray joins = UpdateLocalSession(session, firstSample);
    assert(joins[0].type == SessionEventType::Joined && joins[0].playerId == 0);
    assert(joins[2].type == SessionEventType::Joined && joins[2].playerId == 2);
    assert(session.GetPlayerCount() == 2);

    // A secondary controller that joins before port 0 keeps its physical ID.
    LocalSession secondaryOnly;
    ControllerPadArray secondaryPads{};
    secondaryPads[2].connected = true;
    secondaryPads[2].pressedButtons = 0x00001000U;
    const SessionEventArray secondaryJoin = UpdateLocalSession(secondaryOnly, secondaryPads);
    assert(secondaryJoin[2].type == SessionEventType::Joined);
    assert(secondaryJoin[2].playerId == 2U);
    assert(secondaryOnly.GetPlayer(0U) == nullptr);
    assert(secondaryOnly.GetPlayer(2U) != nullptr);
    // Player 0 keeps Start for the original pause menu; secondary Start is
    // consumed as the join gesture.
    assert((firstSample[0].pressedButtons & 0x00001000U) != 0U);
    assert((firstSample[2].pressedButtons & 0x00001000U) == 0U);

    const PlayerInputArray firstInputs = ReadPlayerInputs(session, firstSample);
    assert(firstInputs[0].active && firstInputs[0].controllerPort == 0);
    assert(firstInputs[2].active && firstInputs[2].controllerPort == 2);
    assert(std::fabs(firstInputs[0].move.y - 1.0F) < 0.0001F);
    assert(std::fabs(firstInputs[0].look.x - 1.0F) < 0.0001F);
    assert(firstInputs[0].attackPressed && firstInputs[0].attackHeld);
    assert(std::fabs(firstInputs[2].move.x - 1.0F) < 0.0001F);
    assert(std::fabs(firstInputs[2].look.y + 1.0F) < 0.0001F);
    assert(firstInputs[2].attackPressed && firstInputs[2].lockOnHeld);

    ControllerPadArray heldSample = sampler.Sample(physicalPads, 4, 0x05U);
    const SessionEventArray noJoins = UpdateLocalSession(session, heldSample);
    assert(noJoins[0].type == SessionEventType::None && noJoins[2].type == SessionEventType::None);
    assert(heldSample[0].pressedButtons == 0U && heldSample[2].pressedButtons == 0U);

    physicalPads[2].button = 0x00008000U | 0x00000020U;
    physicalPads[0].button |= 0x00000010U;
    ControllerPadArray actionSample = sampler.Sample(physicalPads, 4, 0x05U);
    (void)UpdateLocalSession(session, actionSample);
    const PlayerInputArray actionInputs = ReadPlayerInputs(session, actionSample);
    assert(actionInputs[0].attackHeld && !actionInputs[0].attackPressed);
    assert(actionInputs[0].tossPressed && !actionInputs[0].grabPressed);
    assert(actionInputs[2].interactPressed && actionInputs[2].grabPressed);
    assert(!actionInputs[2].attackHeld && !actionInputs[2].tossPressed);

    ControllerPadArray disconnected = sampler.Sample(physicalPads, 4, 0x01U);
    const SessionEventArray leaves = UpdateLocalSession(session, disconnected);
    assert(leaves[2].type == SessionEventType::Left && leaves[2].playerId == 2);
    assert(session.GetPlayerCount() == 1);

    physicalPads[2].button = 0x00001000U;
    ControllerPadArray reconnected = sampler.Sample(physicalPads, 4, 0x05U);
    const SessionEventArray rejoins = UpdateLocalSession(session, reconnected);
    assert(rejoins[2].type == SessionEventType::Joined && rejoins[2].playerId == 2);
    assert(session.GetPlayerCount() == 2);
    assert((reconnected[2].pressedButtons & 0x00001000U) == 0U);

    PlayerInputSettings custom;
    custom.bindings.interact = 0x00000100U;
    custom.bindings.grab = 0U;
    physicalPads[2].button = 0x00001000U | 0x00000100U | 0x00000020U;
    ControllerPadArray customPads = sampler.Sample(physicalPads, 4, 0x05U);
    const SessionEventArray customEvents = UpdateLocalSession(session, customPads);
    assert(customEvents[2].type == SessionEventType::None);
    const PlayerInputArray remapped = ReadPlayerInputs(session, customPads, custom);
    assert(remapped[2].interactPressed && !remapped[2].grabPressed);

    assert(NormalizeAxis(-128) == -1.0F);
    assert(NormalizeAxis(127) == 1.0F);
    assert(NormalizeAxis(0) == 0.0F);

    sampler.Reset();
    const ControllerPadArray resetSample = sampler.Sample(physicalPads, 4, 0x05U);
    assert(resetSample[2].pressedButtons == resetSample[2].heldButtons);

    return 0;
}
