#pragma once

#include <SDL2/SDL_net.h>
#include <nlohmann/json.hpp>

#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace Ocarina4Time {

// Small Anchor-compatible TCP relay client with bounded queues and reconnect backoff.
// All socket operations run on the worker thread; the game thread only exchanges JSON.
class OnlineRelayClient {
  public:
    OnlineRelayClient() = default;
    ~OnlineRelayClient();

    OnlineRelayClient(const OnlineRelayClient&) = delete;
    OnlineRelayClient& operator=(const OnlineRelayClient&) = delete;

    bool Connect(const std::string& host, std::uint16_t port, const std::string& roomCode,
                 const std::string& displayName, const std::string& clientVersion);
    void Disconnect();

    bool IsConnected() const;
    bool IsReady() const;
    std::uint32_t GetLocalPeerId() const;
    bool SendPacket(nlohmann::json packet);
    std::vector<nlohmann::json> DrainIncoming();

  private:
    void Run();
    bool SendHandshake(TCPsocket socket);
    bool SendJson(TCPsocket socket, const nlohmann::json& packet);
    bool SendBytes(TCPsocket socket, const std::string& bytes);
    bool FlushOutgoing(TCPsocket socket);
    void HandleIncomingJson(nlohmann::json payload);
    void HandleReceivedBytes(std::string& buffer, const char* bytes, std::size_t length);
    void ResetConnectionState();
    bool IsValidRoomCode(const std::string& roomCode) const;
    void WaitBeforeRetry();

    std::atomic<bool> mRunning{false};
    std::atomic<bool> mConnected{false};
    std::atomic<bool> mReady{false};
    std::atomic<std::uint32_t> mLocalPeerId{0U};
    std::thread mWorker{};

    std::mutex mIncomingMutex{};
    std::mutex mOutgoingMutex{};
    std::deque<nlohmann::json> mIncomingPackets{};
    std::deque<nlohmann::json> mOutgoingPackets{};

    std::string mHost{};
    std::string mRoomCode{};
    std::string mDisplayName{};
    std::string mClientVersion{};
    std::uint16_t mPort = 0U;
};

} // namespace Ocarina4Time
