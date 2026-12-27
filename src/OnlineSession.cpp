#include "party/OnlineSession.hpp"

#include <algorithm>
#include <cmath>

namespace party {
namespace {

constexpr float kMaximumWorldCoordinate = 1000000.0F;
constexpr float kMaximumVelocity = 100000.0F;
constexpr float kMaximumFacingComponent = 1.5F;
constexpr float kFacingEpsilon = 0.0001F;

bool IsFiniteAndBounded(float value, float maximumMagnitude) {
    return std::isfinite(value) && std::fabs(value) <= maximumMagnitude;
}

bool IsValidPlayerMotion(PlayerMotion motion) {
    return static_cast<std::uint8_t>(motion) <= static_cast<std::uint8_t>(PlayerMotion::Airborne);
}

} // namespace

OnlineSessionResult OnlineSession::OpenRoom(const std::string& roomCode, std::uint32_t localPeerId,
                                            std::uint8_t localPlayerId) {
    if (!IsValidRoomCode(roomCode)) {
        return OnlineSessionResult::InvalidRoomCode;
    }
    if (localPeerId == 0U) {
        return OnlineSessionResult::InvalidPeerId;
    }
    if (localPlayerId >= kMaxLocalPlayers) {
        return OnlineSessionResult::InvalidPlayerId;
    }

    Close();
    mInRoom = true;
    mRoomCode = roomCode;
    mLocalPeerId = localPeerId;
    mLocalPlayerId = localPlayerId;
    return OnlineSessionResult::Success;
}

void OnlineSession::Close() {
    mInRoom = false;
    mRoomCode.clear();
    mLocalPeerId = 0U;
    mLocalPlayerId = 0U;
    mRemotePlayers = {};
}

OnlineSessionResult OnlineSession::RegisterRemotePlayer(std::uint8_t playerId, std::uint32_t peerId) {
    if (!mInRoom) {
        return OnlineSessionResult::NotInRoom;
    }
    if (peerId == 0U || peerId == mLocalPeerId) {
        return OnlineSessionResult::InvalidPeerId;
    }
    if (playerId >= kMaxLocalPlayers) {
        return OnlineSessionResult::InvalidPlayerId;
    }
    if (playerId == mLocalPlayerId) {
        return OnlineSessionResult::SlotOccupied;
    }

    for (std::uint8_t i = 0; i < kMaxLocalPlayers; ++i) {
        if (mRemotePlayers[i].active && mRemotePlayers[i].peerId == peerId) {
            return OnlineSessionResult::PeerAlreadyRegistered;
        }
    }
    if (mRemotePlayers[playerId].active) {
        return OnlineSessionResult::SlotOccupied;
    }

    RemotePlayer& remote = mRemotePlayers[playerId];
    remote = {};
    remote.active = true;
    remote.peerId = peerId;
    remote.player.id = playerId;
    return OnlineSessionResult::Success;
}

bool OnlineSession::RemoveRemotePlayer(std::uint8_t playerId, std::uint32_t peerId) {
    if (playerId >= kMaxLocalPlayers) {
        return false;
    }

    RemotePlayer& remote = mRemotePlayers[playerId];
    if (!remote.active || remote.peerId != peerId) {
        return false;
    }
    remote = {};
    remote.player.id = playerId;
    return true;
}

std::uint8_t OnlineSession::RemoveRemotePlayersForPeer(std::uint32_t peerId) {
    if (peerId == 0U) {
        return 0U;
    }

    std::uint8_t removedMask = 0U;
    for (std::uint8_t playerId = 0; playerId < kMaxLocalPlayers; ++playerId) {
        if (RemoveRemotePlayer(playerId, peerId)) {
            removedMask |= static_cast<std::uint8_t>(1U << playerId);
        }
    }
    return removedMask;
}

OnlineSessionResult OnlineSession::ApplyRemoteSnapshot(const OnlinePlayerSnapshot& snapshot,
                                                       std::uint64_t receiveTimeMs) {
    if (!mInRoom) {
        return OnlineSessionResult::NotInRoom;
    }
    if (snapshot.playerId >= kMaxLocalPlayers) {
        return OnlineSessionResult::InvalidPlayerId;
    }

    RemotePlayer& remote = mRemotePlayers[snapshot.playerId];
    if (!remote.active) {
        return OnlineSessionResult::PeerMismatch;
    }
    if (snapshot.peerId == 0U || snapshot.peerId != remote.peerId) {
        return OnlineSessionResult::PeerMismatch;
    }
    if (!IsValidSnapshot(snapshot)) {
        return OnlineSessionResult::InvalidSnapshot;
    }
    if (remote.hasSnapshot && !IsSequenceNewer(snapshot.sequence, remote.lastSequence)) {
        return OnlineSessionResult::StaleSnapshot;
    }

    remote.hasSnapshot = true;
    remote.lastSequence = snapshot.sequence;
    remote.lastReceiveTimeMs = receiveTimeMs;
    remote.sceneId = snapshot.sceneId;
    remote.roomId = snapshot.roomId;
    remote.entranceIndex = snapshot.entranceIndex;
    remote.player = snapshot.player;
    remote.player.id = snapshot.playerId;
    remote.hasVisualState = snapshot.hasVisualState;
    if (snapshot.hasVisualState) {
        remote.visual = snapshot.visual;
    }

    const float facingLength = std::hypot(remote.player.facingX, remote.player.facingZ);
    if (facingLength <= kFacingEpsilon) {
        remote.player.facingX = 0.0F;
        remote.player.facingZ = 1.0F;
    } else {
        remote.player.facingX /= facingLength;
        remote.player.facingZ /= facingLength;
    }
    return OnlineSessionResult::Success;
}

std::uint8_t OnlineSession::ExpireRemotePlayers(std::uint64_t nowMs, std::uint64_t timeoutMs) {
    std::uint8_t expiredMask = 0U;
    for (std::uint8_t playerId = 0; playerId < kMaxLocalPlayers; ++playerId) {
        RemotePlayer& remote = mRemotePlayers[playerId];
        if (!remote.active || !remote.hasSnapshot || nowMs < remote.lastReceiveTimeMs) {
            continue;
        }
        if (nowMs - remote.lastReceiveTimeMs >= timeoutMs) {
            remote = {};
            remote.player.id = playerId;
            expiredMask |= static_cast<std::uint8_t>(1U << playerId);
        }
    }
    return expiredMask;
}

bool OnlineSession::IsInRoom() const {
    return mInRoom;
}

const std::string& OnlineSession::GetRoomCode() const {
    return mRoomCode;
}

std::uint32_t OnlineSession::GetLocalPeerId() const {
    return mLocalPeerId;
}

std::uint8_t OnlineSession::GetLocalPlayerId() const {
    return mLocalPlayerId;
}

std::uint8_t OnlineSession::GetParticipantCount() const {
    std::uint8_t count = mInRoom ? 1U : 0U;
    for (const RemotePlayer& remote : mRemotePlayers) {
        if (remote.active) {
            ++count;
        }
    }
    return count;
}

const RemotePlayer* OnlineSession::GetRemotePlayer(std::uint8_t playerId) const {
    if (playerId >= kMaxLocalPlayers || !mRemotePlayers[playerId].active) {
        return nullptr;
    }
    return &mRemotePlayers[playerId];
}

const std::array<RemotePlayer, kMaxLocalPlayers>& OnlineSession::GetRemotePlayers() const {
    return mRemotePlayers;
}

void OnlineSession::Reset() {
    Close();
}

bool OnlineSession::IsSequenceNewer(std::uint32_t candidate, std::uint32_t current) {
    const std::uint32_t delta = candidate - current;
    return delta != 0U && delta < 0x80000000U;
}

OnlineRosterSelection SelectOnlineRoster(const std::vector<std::uint32_t>& peerIds,
                                         std::uint32_t localPeerId) {
    OnlineRosterSelection selection{};
    if (localPeerId == 0U) {
        return selection;
    }

    std::vector<std::uint32_t> participants;
    participants.reserve(peerIds.size() + 1U);
    for (const std::uint32_t peerId : peerIds) {
        if (peerId != 0U) {
            participants.push_back(peerId);
        }
    }
    participants.push_back(localPeerId);

    std::sort(participants.begin(), participants.end());
    participants.erase(std::unique(participants.begin(), participants.end()), participants.end());

    const std::size_t admittedCount =
        std::min(participants.size(), static_cast<std::size_t>(kMaxLocalPlayers));
    for (std::size_t i = 0U; i < admittedCount; ++i) {
        if (participants[i] == localPeerId) {
            selection.localPlayerAdmitted = true;
        } else {
            selection.remotePeerIds.push_back(participants[i]);
        }
    }

    if (!selection.localPlayerAdmitted) {
        selection.remotePeerIds.clear();
    }
    return selection;
}

bool OnlineSession::IsValidRoomCode(const std::string& roomCode) {
    if (roomCode.size() < 4U || roomCode.size() > 32U) {
        return false;
    }
    return std::all_of(roomCode.begin(), roomCode.end(), [](unsigned char character) {
        return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
               (character >= '0' && character <= '9') || character == '-' || character == '_';
    });
}

bool OnlineSession::IsValidSnapshot(const OnlinePlayerSnapshot& snapshot) {
    const PlayerState& player = snapshot.player;
    if (snapshot.hasVisualState) {
        const RemotePlayerVisualState& visual = snapshot.visual;
        // Match the valid runtime ranges in Shipwright's PlayerBoots,
        // PlayerShield, PlayerTunic, PlayerItemAction and PlayerModelGroup
        // enums. Reject sentinel values and arbitrary network-controlled
        // indices before they reach the actor/model adapter.
        constexpr std::uint8_t kMaximumBootsValue = 5U;   // PLAYER_BOOTS_MAX - 1
        constexpr std::uint8_t kMaximumShieldValue = 3U;  // PLAYER_SHIELD_MAX - 1
        constexpr std::uint8_t kMaximumTunicValue = 2U;   // PLAYER_TUNIC_MAX - 1
        constexpr std::int8_t kMinimumItemAction = -1;   // unused/none sentinel
        constexpr std::int8_t kMaximumItemAction = 0x42; // PLAYER_IA_MAX - 1
        constexpr std::uint8_t kMaximumModelGroup = 0x0FU; // PLAYER_MODELGROUP_MAX - 1
        if (visual.linkAge > 1U || visual.currentBoots > kMaximumBootsValue ||
            visual.currentShield > kMaximumShieldValue || visual.currentTunic > kMaximumTunicValue ||
            visual.itemAction < kMinimumItemAction || visual.itemAction > kMaximumItemAction ||
            visual.heldItemAction < kMinimumItemAction || visual.heldItemAction > kMaximumItemAction ||
            visual.modelGroup > kMaximumModelGroup ||
            !IsFiniteAndBounded(visual.unknown85C, 100000.0F)) {
            return false;
        }
    }

    if (!IsFiniteAndBounded(player.position.x, kMaximumWorldCoordinate) ||
        !IsFiniteAndBounded(player.position.y, kMaximumWorldCoordinate) ||
        !IsFiniteAndBounded(player.position.z, kMaximumWorldCoordinate) ||
        !IsFiniteAndBounded(player.velocity.x, kMaximumVelocity) ||
        !IsFiniteAndBounded(player.velocity.y, kMaximumVelocity) ||
        !IsFiniteAndBounded(player.velocity.z, kMaximumVelocity) ||
        !IsFiniteAndBounded(player.facingX, kMaximumFacingComponent) ||
        !IsFiniteAndBounded(player.facingZ, kMaximumFacingComponent) ||
        !IsValidPlayerMotion(player.motion)) {
        return false;
    }

    if ((player.carrying.has_value() && *player.carrying >= kMaxLocalPlayers) ||
        (player.carriedBy.has_value() && *player.carriedBy >= kMaxLocalPlayers) ||
        (player.carrying.has_value() && *player.carrying == snapshot.playerId) ||
        (player.carriedBy.has_value() && *player.carriedBy == snapshot.playerId) ||
        (player.carrying.has_value() && player.carriedBy.has_value())) {
        return false;
    }

    if (player.motion == PlayerMotion::Carried && !player.carriedBy.has_value()) {
        return false;
    }
    if (player.motion != PlayerMotion::Carried && player.carriedBy.has_value()) {
        return false;
    }
    if (player.motion != PlayerMotion::Free && player.carrying.has_value()) {
        return false;
    }
    return true;
}

} // namespace party
