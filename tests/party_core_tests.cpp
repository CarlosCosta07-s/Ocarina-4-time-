#include "party/CameraRig.hpp"
#include "party/LocalSession.hpp"
#include "party/PartyInteraction.hpp"
#include "party/SplitScreen.hpp"

#include <cassert>
#include <cmath>
#include <stdexcept>
#include <vector>

int main() {
    using namespace party;

    const auto one = ComputeViewports(1920, 1080, 1);
    assert(one.size() == 1 && one[0].width == 1920 && one[0].height == 1080);

    const auto two = ComputeViewports(1920, 1080, 2);
    assert(two.size() == 2);
    assert(two[0].width + two[1].width == 1920);
    assert(two[0].height == 1080 && two[1].height == 1080);

    const auto twoStacked = ComputeViewports(1920, 1080, 2, TwoPlayerLayout::Stacked);
    assert(twoStacked.size() == 2);
    assert(twoStacked[0].height + twoStacked[1].height == 1080);

    const auto three = ComputeViewports(1920, 1080, 3);
    assert(three.size() == 3);
    assert(three[0].width + three[1].width == 1920);
    assert(three[2].width == 1920);
    assert(three[0].height + three[2].height == 1080);

    const auto four = ComputeViewports(1920, 1080, 4);
    assert(four.size() == 4);
    assert(four[0].width + four[1].width == 1920);
    assert(four[0].height + four[2].height == 1080);

    const auto odd = ComputeViewports(1919, 1079, 4);
    assert(odd.size() == 4);
    assert(odd[0].width + odd[1].width == 1919);
    assert(odd[0].height + odd[2].height == 1079);

    bool rejected = false;
    try {
        (void)ComputeViewports(1920, 1080, 5);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    assert(rejected);

    rejected = false;
    try {
        (void)ComputeViewports(0, 1080, 2);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    assert(rejected);

    PlayerState player0;
    player0.id = 0;
    player0.position = {0.0F, 0.0F, 0.0F};
    player0.facingX = 0.0F;
    player0.facingZ = 1.0F;

    PlayerState player1;
    player1.id = 1;
    player1.position = {0.5F, 0.0F, 0.0F};

    InteractionRules verticalRules{};
    verticalRules.grabRange = 80.0F;
    verticalRules.grabVerticalRange = 64.0F;
    PlayerState highPlayer = player1;
    highPlayer.position.y = 90.0F;
    std::vector<PlayerState> separatedByFloor = {player0, highPlayer};
    assert(!TryGrab(separatedByFloor, 0, 1, verticalRules));
    assert(separatedByFloor[0].motion == PlayerMotion::Free);
    assert(separatedByFloor[1].motion == PlayerMotion::Free);

    InteractionRules invalidRangeRules = verticalRules;
    invalidRangeRules.grabRange = std::nanf("");
    assert(!TryGrab(separatedByFloor, 0, 1, invalidRangeRules));

    std::vector<PlayerState> players = {player0, player1};
    assert(TryGrab(players, 0, 1));
    assert(players[0].carrying == 1);
    assert(players[1].motion == PlayerMotion::Carried);

    InteractionRules invalidCarryOffset = verticalRules;
    invalidCarryOffset.carryOffsetY = std::nanf("");
    std::vector<PlayerState> invalidCarryPlayers = {player0, player1};
    assert(!TryGrab(invalidCarryPlayers, 0, 1, invalidCarryOffset));

    InteractionRules invalidToss = verticalRules;
    invalidToss.tossSpeed = std::nanf("");
    assert(!TossCarried(players, 0, invalidToss));
    assert(players[0].carrying == 1);
    assert(players[1].carriedBy == 0U);
    players[0].position = {4.0F, 2.0F, 8.0F};
    UpdateCarriedPlayers(players, 1.15F, 24.0F);
    assert(std::fabs(players[1].position.x - 4.0F) < 0.0001F);
    assert(std::fabs(players[1].position.y - 3.15F) < 0.0001F);
    assert(std::fabs(players[1].position.z - 32.0F) < 0.0001F);
    assert(TossCarried(players, 0));
    assert(!players[0].carrying.has_value());
    assert(players[1].motion == PlayerMotion::Airborne);

    for (int frame = 0; frame < 300 && players[1].motion == PlayerMotion::Airborne; ++frame) {
        UpdateInteractions(players, 1.0F / 60.0F);
    }
    assert(players[1].motion == PlayerMotion::Free);
    assert(players[1].position.y == 0.0F);

    PlayerState airborne;
    airborne.id = 4;
    airborne.motion = PlayerMotion::Airborne;
    airborne.velocity = {1.0F, 2.0F, 3.0F};
    std::vector<PlayerState> invalidDelta = {airborne};
    UpdateInteractions(invalidDelta, std::nanf(""));
    assert(std::isfinite(invalidDelta[0].position.x));
    assert(std::isfinite(invalidDelta[0].position.y));
    assert(std::isfinite(invalidDelta[0].position.z));

    PlayerState carrier;
    carrier.id = 2;
    PlayerState passenger;
    passenger.id = 3;
    passenger.position = {0.2F, 0.0F, 0.0F};
    std::vector<PlayerState> abandoned = {carrier, passenger};
    assert(TryGrab(abandoned, 2, 3));
    abandoned.erase(abandoned.begin());
    SanitizeInteractions(abandoned);
    assert(abandoned[0].motion == PlayerMotion::Free);
    assert(!abandoned[0].carriedBy.has_value());

    PlayerState orphanCarrier;
    orphanCarrier.id = 2;
    PlayerState orphanPassenger;
    orphanPassenger.id = 3;
    orphanPassenger.position = {0.2F, 0.0F, 0.0F};
    std::vector<PlayerState> missingTarget = {orphanCarrier, orphanPassenger};
    assert(TryGrab(missingTarget, 2, 3));
    missingTarget.pop_back();
    SanitizeInteractions(missingTarget);
    assert(!missingTarget[0].carrying.has_value());

    LocalSession session;
    assert(!session.IsActive());
    assert(session.GetPlayerCount() == 0);
    assert(session.JoinControllerPort(2) == JoinResult::Joined);
    assert(session.JoinControllerPort(2) == JoinResult::AlreadyJoined);
    assert(session.JoinControllerPort(0) == JoinResult::Joined);
    assert(session.JoinControllerPort(3) == JoinResult::Joined);
    assert(session.JoinControllerPort(1) == JoinResult::Joined);
    assert(session.GetPlayerCount() == 4);
    assert(session.JoinControllerPort(4) == JoinResult::InvalidControllerPort);
    assert(session.FindPlayerForControllerPort(2) == 2);
    assert(session.FindPlayerForControllerPort(0) == 0);
    assert(session.GetPlayer(0) != nullptr && session.GetPlayer(0)->controllerPort == 0);
    assert(session.GetPlayer(2) != nullptr && session.GetPlayer(2)->controllerPort == 2);
    assert(session.GetPlayer(4) == nullptr);
    assert(session.LeaveControllerPort(0));
    assert(session.GetPlayerCount() == 3);
    assert(!session.LeaveControllerPort(0));
    assert(session.JoinControllerPort(0) == JoinResult::Joined);
    assert(session.GetPlayerCount() == 4);
    session.Reset();
    assert(!session.IsActive() && session.GetPlayerCount() == 0);

    const StickInput insideDeadzone = NormalizeStick(0.05F, -0.05F, 0.12F);
    assert(insideDeadzone.x == 0.0F && insideDeadzone.y == 0.0F);
    const StickInput horizontal = NormalizeStick(0.5F, 0.0F, 0.1F);
    assert(std::fabs(horizontal.x - (0.4F / 0.9F)) < 0.0001F);
    assert(horizontal.y == 0.0F);
    const StickInput diagonal = NormalizeStick(1.0F, 1.0F, 0.1F);
    assert(std::fabs(std::sqrt(diagonal.x * diagonal.x + diagonal.y * diagonal.y) - 1.0F) < 0.0001F);
    const StickInput clamped = NormalizeStick(2.0F, 0.0F, 0.0F);
    assert(clamped.x == 1.0F && clamped.y == 0.0F);
    const StickInput invalidStick = NormalizeStick(std::nanf(""), 0.4F, std::nanf(""));
    assert(std::isfinite(invalidStick.x) && std::isfinite(invalidStick.y));

    CameraRig camera0;
    CameraRig camera1;
    UpdateCameraRig(camera0, {0.0F, 1.0F, 0.0F}, 0.0F, {}, 1.0F / 60.0F);
    UpdateCameraRig(camera1, {10.0F, 1.0F, 0.0F}, 1.0F, {}, 1.0F / 60.0F);
    assert(camera0.initialized && camera1.initialized);
    assert(std::fabs(camera0.focus.x) < 0.0001F);
    assert(std::fabs(camera1.focus.x - 10.0F) < 0.0001F);
    const float untouchedYaw = camera1.yaw;
    UpdateCameraRig(camera0, {0.0F, 1.0F, 0.0F}, 0.0F, {1.0F, 0.0F, false}, 1.0F / 60.0F);
    assert(std::fabs(camera1.yaw - untouchedYaw) < 0.0001F);
    assert(std::fabs(camera0.yaw) > 0.001F);
    const float yawBeforeRecenter = camera0.yaw;
    for (int frame = 0; frame < 120; ++frame) {
        UpdateCameraRig(camera0, {0.0F, 1.0F, 0.0F}, 0.0F, {0.0F, 0.0F, true}, 1.0F / 60.0F);
    }
    assert(std::fabs(camera0.yaw) < std::fabs(yawBeforeRecenter));
    const float focusBeforeMove = camera0.focus.x;
    UpdateCameraRig(camera0, {5.0F, 1.0F, 0.0F}, 0.0F, {}, 1.0F / 60.0F);
    assert(camera0.focus.x > focusBeforeMove && camera0.focus.x < 5.0F);

    return 0;
}
