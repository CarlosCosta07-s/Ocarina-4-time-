#pragma once

#include "party/LocalSession.hpp"
#include "party/Types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace party {

constexpr std::size_t kRemoteSkeletonLimbCount = 24U;

struct ShortVec3 {
    std::int16_t x = 0;
    std::int16_t y = 0;
    std::int16_t z = 0;
};

struct RemotePlayerVisualState {
    std::uint8_t linkAge = 1U;
    std::array<ShortVec3, kRemoteSkeletonLimbCount> jointTable{};
    ShortVec3 previousTranslation{};
    ShortVec3 upperLimbRotation{};
    std::uint8_t movementFlags = 0U;
    std::uint8_t currentBoots = 0U;
    std::uint8_t currentShield = 0U;
    std::uint8_t currentTunic = 0U;
    std::uint8_t buttonItem0 = 0U;
    std::int8_t itemAction = -1;
    std::int8_t heldItemAction = -1;
    std::uint8_t modelGroup = 0U;
    std::int16_t unknown862 = 0;
    float unknown85C = 0.0F;
};

struct OnlinePlayerSnapshot {
    std::uint32_t peerId = 0;
    std::uint8_t playerId = 0;
    std::uint32_t sequence = 0;
    std::uint16_t sceneId = 0;
    std::int16_t roomId = -1;
    std::uint32_t entranceIndex = 0;
    PlayerState player{};
    RemotePlayerVisualState visual{};
    bool hasVisualState = false;
};

struct RemotePlayer {
    bool active = false;
    bool hasSnapshot = false;
    bool hasVisualState = false;
    std::uint32_t peerId = 0;
    std::uint32_t lastSequence = 0;
    std::uint64_t lastReceiveTimeMs = 0;
    std::uint16_t sceneId = 0;
    std::int16_t roomId = -1;
    std::uint32_t entranceIndex = 0;
    PlayerState player{};
    RemotePlayerVisualState visual{};
};

// Deterministic room selection shared by all clients. The lowest four Anchor
// client IDs form the active roster; clients outside it remain relay-connected
// but do not take part in the game session.
struct OnlineRosterSelection {
    bool localPlayerAdmitted = false;
    std::vector<std::uint32_t> remotePeerIds{};
};

OnlineRosterSelection SelectOnlineRoster(const std::vector<std::uint32_t>& peerIds,
                                         std::uint32_t localPeerId);

enum class OnlineSessionResult : std::uint8_t {
    Success,
    InvalidRoomCode,
    InvalidPeerId,
    InvalidPlayerId,
    NotInRoom,
    SlotOccupied,
    PeerAlreadyRegistered,
    PeerMismatch,
    InvalidSnapshot,
    StaleSnapshot,
};

class OnlineSession {
  public:
    static constexpr std::uint64_t kDefaultRemoteTimeoutMs = 5000U;

    OnlineSessionResult OpenRoom(const std::string& roomCode, std::uint32_t localPeerId,
                                 std::uint8_t localPlayerId);
    void Close();

    OnlineSessionResult RegisterRemotePlayer(std::uint8_t playerId, std::uint32_t peerId);
    bool RemoveRemotePlayer(std::uint8_t playerId, std::uint32_t peerId);
    std::uint8_t RemoveRemotePlayersForPeer(std::uint32_t peerId);

    OnlineSessionResult ApplyRemoteSnapshot(const OnlinePlayerSnapshot& snapshot,
                                            std::uint64_t receiveTimeMs);
    std::uint8_t ExpireRemotePlayers(
        std::uint64_t nowMs, std::uint64_t timeoutMs = kDefaultRemoteTimeoutMs);

    bool IsInRoom() const;
    const std::string& GetRoomCode() const;
    std::uint32_t GetLocalPeerId() const;
    std::uint8_t GetLocalPlayerId() const;
    std::uint8_t GetParticipantCount() const;
    const RemotePlayer* GetRemotePlayer(std::uint8_t playerId) const;
    const std::array<RemotePlayer, kMaxLocalPlayers>& GetRemotePlayers() const;

    void Reset();

    static bool IsSequenceNewer(std::uint32_t candidate, std::uint32_t current);

  private:
    static bool IsValidRoomCode(const std::string& roomCode);
    static bool IsValidSnapshot(const OnlinePlayerSnapshot& snapshot);

    bool mInRoom = false;
    std::string mRoomCode{};
    std::uint32_t mLocalPeerId = 0;
    std::uint8_t mLocalPlayerId = 0;
    std::array<RemotePlayer, kMaxLocalPlayers> mRemotePlayers{};
};

} // namespace party
