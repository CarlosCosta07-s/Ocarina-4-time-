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
    assert(session.ApplyRemoteSnapshot(first, 1000U) == OnlineSessionResult::Success);

    const RemotePlayer* remote = session.GetRemotePlayer(1U);
    assert(remote != nullptr && remote->hasSnapshot);
    assert(remote->player.id == 1U);
    assert(remote->player.position.x == 12.0F);
    assert(remote->player.facingX > 0.44F && remote->player.facingX < 0.45F);
    assert(remote->player.facingZ > 0.89F && remote->player.facingZ < 0.90F);
    assert(remote->sceneId == 7U && remote->roomId == 2);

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

    assert(session.ExpireRemotePlayers(6199U) == 0U);
    assert(session.ExpireRemotePlayers(6200U) == (1U << 1U));
    assert(session.GetRemotePlayer(1U) == nullptr);
    assert(session.GetParticipantCount() == 2U);

    assert(session.RemoveRemotePlayersForPeer(30U) == (1U << 2U));
    assert(session.GetParticipantCount() == 1U);
    assert(!session.RemoveRemotePlayer(2U, 30U));

    assert(OnlineSession::IsSequenceNewer(0U, 0xFFFFFFFFU));
    assert(!OnlineSession::IsSequenceNewer(0xFFFFFFFFU, 0U));

    session.Close();
    assert(!session.IsInRoom());
    assert(session.GetRoomCode().empty());
    assert(session.RegisterRemotePlayer(1U, 20U) == OnlineSessionResult::NotInRoom);
    assert(session.ApplyRemoteSnapshot(first, 2000U) == OnlineSessionResult::NotInRoom);

    return 0;
}
