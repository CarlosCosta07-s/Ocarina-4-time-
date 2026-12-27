#pragma once

#include "soh/Network/Network.h"

#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace Ocarina4Time {

// Uses the existing Anchor TCP relay protocol. The relay forwards packets;
// game simulation and player-state validation remain in the Ocarina 4 Time core.
class OnlineRelayClient final : public Network {
  public:
    OnlineRelayClient() = default;
    ~OnlineRelayClient();

    bool Connect(const std::string& host, std::uint16_t port, const std::string& roomCode,
                 const std::string& displayName, const std::string& clientVersion);
    void Disconnect();

    bool IsReady() const;
    std::uint32_t GetLocalPeerId() const;
    bool SendPacket(nlohmann::json packet);
    std::vector<nlohmann::json> DrainIncoming();

    void OnConnected() override;
    void OnDisconnected() override;
    void OnIncomingJson(nlohmann::json payload) override;
    void ProcessOutgoingPackets() override;

  private:
    bool IsValidRoomCode(const std::string& roomCode) const;
    void SendHandshake();

    std::atomic<bool> mReady{false};
    std::atomic<std::uint32_t> mLocalPeerId{0U};
    std::mutex mIncomingMutex{};
    std::mutex mOutgoingMutex{};
    std::deque<nlohmann::json> mIncomingPackets{};
    std::deque<nlohmann::json> mOutgoingPackets{};
    std::string mHost{};
    std::string mRoomCode{};
    std::string mDisplayName{};
    std::string mClientVersion{};
    std::uint16_t mPort = 0;
    bool mStarted = false;
};

} // namespace Ocarina4Time
