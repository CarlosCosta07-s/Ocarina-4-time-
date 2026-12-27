#include "OnlineRelayClient.hpp"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <chrono>
#include <exception>
#include <iterator>
#include <limits>
#include <utility>

namespace Ocarina4Time {
namespace {

constexpr std::size_t kMaximumQueuedPackets = 256U;
constexpr std::size_t kMaximumIncomingPackets = 1024U;
constexpr std::size_t kMaximumReceiveBufferBytes = 2U * 1024U * 1024U;
constexpr std::size_t kReceiveChunkBytes = 4096U;
constexpr std::uint32_t kSocketPollIntervalMs = 50U;
constexpr std::uint32_t kReconnectDelayMs = 1000U;

} // namespace

OnlineRelayClient::~OnlineRelayClient() {
    Disconnect();
}

bool OnlineRelayClient::Connect(const std::string& host, std::uint16_t port,
                                const std::string& roomCode, const std::string& displayName,
                                const std::string& clientVersion) {
    if (host.empty() || port == 0U || !IsValidRoomCode(roomCode)) {
        return false;
    }

    Disconnect();

    mHost = host;
    mPort = port;
    mRoomCode = roomCode;
    mDisplayName = displayName.empty() ? "Ocarina 4 Time Player" : displayName;
    mClientVersion = clientVersion;
    ResetConnectionState();

    mRunning.store(true);
    try {
        mWorker = std::thread(&OnlineRelayClient::Run, this);
    } catch (const std::exception& error) {
        mRunning.store(false);
        SPDLOG_ERROR("[Ocarina4Time] Failed to start relay worker: {}", error.what());
        return false;
    }
    return true;
}

void OnlineRelayClient::Disconnect() {
    mRunning.store(false);
    if (mWorker.joinable()) {
        mWorker.join();
    }
    ResetConnectionState();
}

bool OnlineRelayClient::IsConnected() const {
    return mConnected.load();
}

bool OnlineRelayClient::IsReady() const {
    return mReady.load();
}

std::uint32_t OnlineRelayClient::GetLocalPeerId() const {
    return mLocalPeerId.load();
}

bool OnlineRelayClient::SendPacket(nlohmann::json packet) {
    if (!packet.is_object() || !packet.contains("type") || !packet["type"].is_string()) {
        return false;
    }

    // Serialize the readiness check with ResetConnectionState(). Otherwise a
    // packet can be queued after a disconnect has already cleared the queue and
    // then leak into the next connection with the previous peer ID.
    std::lock_guard<std::mutex> lock(mOutgoingMutex);
    if (!mReady.load()) {
        return false;
    }

    const std::uint32_t peerId = mLocalPeerId.load();
    if (peerId == 0U) {
        return false;
    }

    packet["clientId"] = peerId;
    packet["quiet"] = true;

    if (mOutgoingPackets.size() >= kMaximumQueuedPackets) {
        // The current transport only queues replaceable player-state snapshots.
        mOutgoingPackets.pop_front();
    }
    mOutgoingPackets.push_back(std::move(packet));
    return true;
}

std::vector<nlohmann::json> OnlineRelayClient::DrainIncoming() {
    std::deque<nlohmann::json> pending;
    {
        std::lock_guard<std::mutex> lock(mIncomingMutex);
        pending.swap(mIncomingPackets);
    }
    return {std::make_move_iterator(pending.begin()), std::make_move_iterator(pending.end())};
}

void OnlineRelayClient::Run() {
    while (mRunning.load()) {
        IPaddress address{};
        if (SDLNet_ResolveHost(&address, mHost.c_str(), mPort) == -1) {
            SPDLOG_WARN("[Ocarina4Time] Relay DNS lookup failed: {}", SDLNet_GetError());
            WaitBeforeRetry();
            continue;
        }

        TCPsocket socket = SDLNet_TCP_Open(&address);
        if (socket == nullptr) {
            SPDLOG_WARN("[Ocarina4Time] Relay connection failed: {}", SDLNet_GetError());
            WaitBeforeRetry();
            continue;
        }

        SDLNet_SocketSet socketSet = SDLNet_AllocSocketSet(1);
        if (socketSet == nullptr || SDLNet_TCP_AddSocket(socketSet, socket) < 0) {
            SPDLOG_ERROR("[Ocarina4Time] Could not monitor relay socket: {}", SDLNet_GetError());
            if (socketSet != nullptr) {
                SDLNet_FreeSocketSet(socketSet);
            }
            SDLNet_TCP_Close(socket);
            WaitBeforeRetry();
            continue;
        }

        mConnected.store(true);
        SPDLOG_INFO("[Ocarina4Time] Connected to Anchor relay {}:{}", mHost, mPort);
        bool connectionAlive = SendHandshake(socket);
        std::string receiveBuffer{};

        while (mRunning.load() && connectionAlive) {
            connectionAlive = FlushOutgoing(socket);
            if (!connectionAlive) {
                break;
            }

            const int socketsReady = SDLNet_CheckSockets(socketSet, kSocketPollIntervalMs);
            if (socketsReady < 0) {
                SPDLOG_WARN("[Ocarina4Time] Relay socket poll failed: {}", SDLNet_GetError());
                break;
            }
            if (socketsReady == 0 || !SDLNet_SocketReady(socket)) {
                continue;
            }

            char receiveChunk[kReceiveChunkBytes]{};
            const int received = SDLNet_TCP_Recv(socket, receiveChunk, static_cast<int>(sizeof(receiveChunk)));
            if (received <= 0) {
                SPDLOG_INFO("[Ocarina4Time] Relay connection closed: {}", SDLNet_GetError());
                break;
            }

            if (receiveBuffer.size() + static_cast<std::size_t>(received) > kMaximumReceiveBufferBytes) {
                SPDLOG_WARN("[Ocarina4Time] Relay receive buffer exceeded its limit");
                break;
            }
            HandleReceivedBytes(receiveBuffer, receiveChunk, static_cast<std::size_t>(received));
        }

        ResetConnectionState();
        SDLNet_TCP_DelSocket(socketSet, socket);
        SDLNet_FreeSocketSet(socketSet);
        SDLNet_TCP_Close(socket);

        if (mRunning.load()) {
            SPDLOG_INFO("[Ocarina4Time] Reconnecting to relay in {} ms", kReconnectDelayMs);
            WaitBeforeRetry();
        }
    }
}

bool OnlineRelayClient::SendHandshake(TCPsocket socket) {
    nlohmann::json handshake;
    handshake["type"] = "HANDSHAKE";
    // Isolate Ocarina 4 Time sessions from ordinary Anchor player rooms.
    handshake["roomId"] = "o4t-" + mRoomCode;
    handshake["roomState"] = {
        {"ownerClientId", 0},
        {"pvpMode", 0},
        {"showLocationsMode", 0},
        {"teleportMode", 0},
        {"syncItemsAndFlags", 0},
    };
    handshake["clientState"] = {
        {"name", mDisplayName},
        {"color", {{"r", 100}, {"g", 220}, {"b", 255}}},
        {"clientVersion", mClientVersion},
        {"teamId", "o4t"},
        {"online", true},
        {"seed", 0},
        {"isSaveLoaded", true},
        {"isGameComplete", false},
        {"sceneNum", 0},
        {"curRoomNum", 0},
        {"entranceIndex", 0},
    };
    return SendJson(socket, handshake);
}

bool OnlineRelayClient::SendJson(TCPsocket socket, const nlohmann::json& packet) {
    std::string serialized = packet.dump();
    serialized.push_back('\0');
    return SendBytes(socket, serialized);
}

bool OnlineRelayClient::SendBytes(TCPsocket socket, const std::string& bytes) {
    std::size_t sentTotal = 0U;
    while (sentTotal < bytes.size() && mRunning.load()) {
        const std::size_t remaining = bytes.size() - sentTotal;
        const int chunkLength = static_cast<int>(
            std::min(remaining, static_cast<std::size_t>(std::numeric_limits<int>::max())));
        const int sent = SDLNet_TCP_Send(socket, bytes.data() + sentTotal, chunkLength);
        if (sent <= 0) {
            SPDLOG_WARN("[Ocarina4Time] Relay send failed: {}", SDLNet_GetError());
            return false;
        }
        sentTotal += static_cast<std::size_t>(sent);
    }
    return sentTotal == bytes.size();
}

bool OnlineRelayClient::FlushOutgoing(TCPsocket socket) {
    std::deque<nlohmann::json> pending;
    {
        std::lock_guard<std::mutex> lock(mOutgoingMutex);
        pending.swap(mOutgoingPackets);
    }

    for (const nlohmann::json& packet : pending) {
        if (!SendJson(socket, packet)) {
            return false;
        }
    }
    return true;
}

void OnlineRelayClient::HandleIncomingJson(nlohmann::json payload) {
    const std::string type = payload.value("type", std::string{});
    if (type == "ALL_CLIENT_STATE" && payload.contains("state") && payload["state"].is_array()) {
        for (const nlohmann::json& peer : payload["state"]) {
            if (!peer.is_object() || !peer.value("self", false)) {
                continue;
            }
            const std::uint64_t peerId = peer.value("clientId", std::uint64_t{0});
            if (peerId > 0U && peerId <= std::numeric_limits<std::uint32_t>::max()) {
                mLocalPeerId.store(static_cast<std::uint32_t>(peerId));
                mReady.store(true);
            }
            break;
        }
    } else if (type == "DISABLE_ANCHOR") {
        mReady.store(false);
        mLocalPeerId.store(0U);
    }

    std::lock_guard<std::mutex> lock(mIncomingMutex);
    if (mIncomingPackets.size() >= kMaximumIncomingPackets) {
        mIncomingPackets.pop_front();
    }
    mIncomingPackets.push_back(std::move(payload));
}

void OnlineRelayClient::HandleReceivedBytes(std::string& buffer, const char* bytes, std::size_t length) {
    buffer.append(bytes, length);
    std::size_t delimiter = buffer.find('\0');
    while (delimiter != std::string::npos) {
        const std::string packet = buffer.substr(0, delimiter);
        buffer.erase(0, delimiter + 1U);
        if (!packet.empty()) {
            try {
                HandleIncomingJson(nlohmann::json::parse(packet));
            } catch (const std::exception& error) {
                SPDLOG_WARN("[Ocarina4Time] Ignoring malformed relay packet: {}", error.what());
            } catch (...) {
                SPDLOG_WARN("[Ocarina4Time] Ignoring malformed relay packet");
            }
        }
        delimiter = buffer.find('\0');
    }
}

void OnlineRelayClient::ResetConnectionState() {
    mConnected.store(false);
    mReady.store(false);
    mLocalPeerId.store(0U);
    {
        std::lock_guard<std::mutex> lock(mIncomingMutex);
        mIncomingPackets.clear();
    }
    {
        std::lock_guard<std::mutex> lock(mOutgoingMutex);
        mOutgoingPackets.clear();
    }
}

bool OnlineRelayClient::IsValidRoomCode(const std::string& roomCode) const {
    if (roomCode.size() < 4U || roomCode.size() > 32U) {
        return false;
    }
    return std::all_of(roomCode.begin(), roomCode.end(), [](unsigned char character) {
        return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
               (character >= '0' && character <= '9') || character == '-' || character == '_';
    });
}

void OnlineRelayClient::WaitBeforeRetry() {
    constexpr std::uint32_t kWaitStepMs = 25U;
    for (std::uint32_t elapsed = 0U; elapsed < kReconnectDelayMs && mRunning.load();
         elapsed += kWaitStepMs) {
        std::this_thread::sleep_for(std::chrono::milliseconds(kWaitStepMs));
    }
}

} // namespace Ocarina4Time
