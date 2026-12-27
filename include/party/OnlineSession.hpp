#pragma once

#include "party/LocalSession.hpp"
#include "party/Types.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace party {

// One online installation currently owns one player seat. A later transport
// adapter can extend this to multiple local seats without changing snapshots.
struct OnlinePlayerSnapshot {
    std::uint32_t peerId = 0;
    std::uint8_t playerId = 0;
    std::uint32_t sequence = 0;
    std::uint16_t sceneId = 0;
    std::int16_t roomId = -1;
    std::uint32_t entranceIndex = 0;
    PlayerState player{};
};

struct RemotePlayer {
    bool active = false;
    bool hasSnapshot = false;
    std::uint32_t peerId = 0;
    std::uint32_t lastSequence = 0;
    std::uint64_t lastReceiveTimeMs = 0;
    std::uint16_t sceneId = 0;
    std::int16_t roomId = -1;
    std::uint32_t entranceIndex = 0;
    PlayerState player{};
};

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
