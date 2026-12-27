#include "party/OnlineSession.hpp"

#include <cassert>
#include <limits>

int main() {
    using namespace party;

    OnlineSession session;
    assert(session.OpenRoom("ABCD-1234", 10U, 0U) == OnlineSessionResult::Success);
    assert(session.IsInRoom());
    assert(session.GetParticipantCount() == 1U);
    assert(session.OpenRoom("bad code", 10U, 0U) == OnlineSessionResult::InvalidRoomCode);
    assert(session.RegisterRemotePlayer(0U, 20U) == OnlineSessionResult::SlotOccupied);
    assert(session.RegisterRemotePlayer(1U, 0U) == OnlineSessionResult::InvalidPeerId);
    assert(session.RegisterRemotePlayer(1U, 20U) == OnlineSessionResult::Success);
    assert(session.RegisterRemotePlayer(2U, 20U) == OnlineSessionResult::PeerAlreadyRegistered);
    assert(session.RegisterRemotePlayer(2U, 30U) == OnlineSessionResult::Success);
    assert(session.GetParticipantCount() == 3U);

    OnlinePlayerSnapshot first{};
    first.peerId = 20U;
    first.playerId = 1U;
    first.sequence = 1U;
    first.sceneId = 7U;
    first.roomId = 2;
    first.entranceIndex = 0x1234U;
    first.player.position = {12.0F, 34.0F, 56.0F};
    first.player.facingX = 0.5F;
    first.player.facingZ = 1.0F;
    first.hasVisualState = true;
    first.visual.linkAge = 0U;
    first.visual.jointTable[7] = {120, -240, 360};
    first.visual.currentBoots = 2U;
    first.visual.currentTunic = 1U;
    first.visual.modelGroup = 4U;
    first.visual.unknown85C = 12.5F;
    assert(session.ApplyRemoteSnapshot(first, 1000U) == OnlineSessionResult::Success);

    const RemotePlayer* remote = session.GetRemotePlayer(1U);
    assert(remote != nullptr && remote->hasSnapshot);
    assert(remote->player.id == 1U);
    assert(remote->player.position.x == 12.0F);
    assert(remote->player.facingX > 0.44F && remote->player.facingX < 0.45F);
    assert(remote->player.facingZ > 0.89F && remote->player.facingZ < 0.90F);
    assert(remote->sceneId == 7U && remote->roomId == 2);
    assert(remote->hasVisualState);
    assert(remote->visual.linkAge == 0U);
    assert(remote->visual.jointTable[7].y == -240);
    assert(remote->visual.currentBoots == 2U);
    assert(remote->visual.modelGroup == 4U);
    assert(remote->visual.unknown85C == 12.5F);

    assert(session.ApplyRemoteSnapshot(first, 1100U) == OnlineSessionResult::StaleSnapshot);
    first.sequence = 2U;
    first.player.position.x = std::numeric_limits<float>::quiet_NaN();
    assert(session.ApplyRemoteSnapshot(first, 1200U) == OnlineSessionResult::InvalidSnapshot);
    first.player.position.x = 13.0F;
    first.peerId = 99U;
    assert(session.ApplyRemoteSnapshot(first, 1200U) == OnlineSessionResult::PeerMismatch);
    first.peerId = 20U;
    assert(session.ApplyRemoteSnapshot(first, 1200U) == OnlineSessionResult::Success);

    first.sequence = 3U;
    first.player.motion = PlayerMotion::Carried;
    first.player.carriedBy.reset();
    assert(session.ApplyRemoteSnapshot(first, 1300U) == OnlineSessionResult::InvalidSnapshot);
    first.player.motion = PlayerMotion::Free;
    first.sequence = 4U;
    first.visual.linkAge = 2U;
    assert(session.ApplyRemoteSnapshot(first, 1400U) == OnlineSessionResult::InvalidSnapshot);
    first.visual.linkAge = 1U;
    first.visual.unknown85C = std::numeric_limits<float>::infinity();
    assert(session.ApplyRemoteSnapshot(first, 1500U) == OnlineSessionResult::InvalidSnapshot);
    first.visual.unknown85C = 12.5F;

    first.sequence = 5U;
    first.visual.currentBoots = 6U; // PLAYER_BOOTS_MAX sentinel
    assert(session.ApplyRemoteSnapshot(first, 1600U) == OnlineSessionResult::InvalidSnapshot);
    first.visual.currentBoots = 2U;
    first.visual.currentShield = 4U; // PLAYER_SHIELD_MAX sentinel
    assert(session.ApplyRemoteSnapshot(first, 1700U) == OnlineSessionResult::InvalidSnapshot);
    first.visual.currentShield = 0U;
    first.visual.currentTunic = 3U; // PLAYER_TUNIC_MAX sentinel
    assert(session.ApplyRemoteSnapshot(first, 1800U) == OnlineSessionResult::InvalidSnapshot);
    first.visual.currentTunic = 1U;
    first.visual.itemAction = 0x43; // PLAYER_IA_MAX sentinel
    assert(session.ApplyRemoteSnapshot(first, 1900U) == OnlineSessionResult::InvalidSnapshot);
    first.visual.itemAction = -1;
    first.visual.heldItemAction = -2;
    assert(session.ApplyRemoteSnapshot(first, 2000U) == OnlineSessionResult::InvalidSnapshot);
    first.visual.heldItemAction = -1;
    first.visual.modelGroup = 0x10U; // PLAYER_MODELGROUP_MAX sentinel
    assert(session.ApplyRemoteSnapshot(first, 2100U) == OnlineSessionResult::InvalidSnapshot);
    // The final in-range values from the upstream enums remain accepted.
    first.visual.currentBoots = 5U;
    first.visual.currentShield = 3U;
    first.visual.currentTunic = 2U;
    first.visual.itemAction = 0x42;
    first.visual.heldItemAction = 0x42;
    first.visual.modelGroup = 0x0FU;
    first.sequence = 6U;
    assert(session.ApplyRemoteSnapshot(first, 2200U) == OnlineSessionResult::Success);
    remote = session.GetRemotePlayer(1U);
    assert(remote != nullptr);
    assert(remote->visual.currentBoots == 5U);
    assert(remote->visual.currentShield == 3U);
    assert(remote->visual.currentTunic == 2U);
    assert(remote->visual.itemAction == 0x42);
    assert(remote->visual.heldItemAction == 0x42);
    assert(remote->visual.modelGroup == 0x0FU);

    assert(session.ExpireRemotePlayers(7199U) == 0U);
    assert(session.ExpireRemotePlayers(7200U) == (1U << 1U));
    assert(session.GetRemotePlayer(1U) == nullptr);
    assert(session.GetParticipantCount() == 2U);

    assert(session.RemoveRemotePlayersForPeer(30U) == (1U << 2U));
    assert(session.GetParticipantCount() == 1U);
    assert(!session.RemoveRemotePlayer(2U, 30U));

    const OnlineRosterSelection firstFour = SelectOnlineRoster({400U, 200U, 300U, 200U}, 100U);
    assert(firstFour.localPlayerAdmitted);
    assert(firstFour.remotePeerIds.size() == 3U);
    assert(firstFour.remotePeerIds[0] == 200U);
    assert(firstFour.remotePeerIds[1] == 300U);
    assert(firstFour.remotePeerIds[2] == 400U);

    const OnlineRosterSelection laterClient = SelectOnlineRoster({100U, 200U, 300U, 400U}, 500U);
    assert(!laterClient.localPlayerAdmitted);
    assert(laterClient.remotePeerIds.empty());

    const OnlineRosterSelection middleClient = SelectOnlineRoster({100U, 300U, 400U, 500U}, 200U);
    assert(middleClient.localPlayerAdmitted);
    assert(middleClient.remotePeerIds.size() == 3U);
    assert(middleClient.remotePeerIds[0] == 100U);
    assert(middleClient.remotePeerIds[1] == 300U);
    assert(middleClient.remotePeerIds[2] == 400U);

    assert(!SelectOnlineRoster({10U, 20U}, 0U).localPlayerAdmitted);

    assert(OnlineSession::IsSequenceNewer(0U, 0xFFFFFFFFU));
    assert(!OnlineSession::IsSequenceNewer(0xFFFFFFFFU, 0U));

    session.Close();
    assert(!session.IsInRoom());
    assert(session.GetRoomCode().empty());
    assert(session.RegisterRemotePlayer(1U, 20U) == OnlineSessionResult::NotInRoom);
    assert(session.ApplyRemoteSnapshot(first, 2000U) == OnlineSessionResult::NotInRoom);

    return 0;
}
