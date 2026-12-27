#include "OnlineRelayClient.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <utility>

namespace Ocarina4Time {
namespace {

constexpr std::size_t kMaximumQueuedPackets = 256U;
constexpr std::size_t kMaximumIncomingPackets = 1024U;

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

    if (mStarted) {
        if (mHost == host && mPort == port && mRoomCode == roomCode &&
            mDisplayName == displayName && mClientVersion == clientVersion) {
            return true;
        }
        Disconnect();
    }

    mHost = host;
    mPort = port;
    mRoomCode = roomCode;
    mDisplayName = displayName.empty() ? "Ocarina 4 Time Player" : displayName;
    mClientVersion = clientVersion;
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

    mStarted = true;
    Network::Enable(mHost.c_str(), mPort);
    return true;
}

void OnlineRelayClient::Disconnect() {
    if (mStarted) {
        Network::Disable();
        mStarted = false;
    }
    mReady.store(false);
    mLocalPeerId.store(0U);
    std::lock_guard<std::mutex> incomingLock(mIncomingMutex);
    mIncomingPackets.clear();
    std::lock_guard<std::mutex> outgoingLock(mOutgoingMutex);
    mOutgoingPackets.clear();
}

bool OnlineRelayClient::IsReady() const {
    return mReady.load();
}

std::uint32_t OnlineRelayClient::GetLocalPeerId() const {
    return mLocalPeerId.load();
}

bool OnlineRelayClient::SendPacket(nlohmann::json packet) {
    if (!mReady.load() || !packet.is_object() || !packet.contains("type")) {
        return false;
    }

    packet["clientId"] = mLocalPeerId.load();
    packet["quiet"] = true;

    std::lock_guard<std::mutex> lock(mOutgoingMutex);
    if (mOutgoingPackets.size() >= kMaximumQueuedPackets) {
        // Keep the newest state packets; old snapshots are no longer useful.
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

void OnlineRelayClient::OnConnected() {
    SendHandshake();
}

void OnlineRelayClient::OnDisconnected() {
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

void OnlineRelayClient::OnIncomingJson(nlohmann::json payload) {
    if (payload.value("type", std::string{}) == "ALL_CLIENT_STATE" &&
        payload.contains("state") && payload["state"].is_array()) {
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
    } else if (payload.value("type", std::string{}) == "DISABLE_ANCHOR") {
        mReady.store(false);
        mLocalPeerId.store(0U);
    }

    std::lock_guard<std::mutex> lock(mIncomingMutex);
    if (mIncomingPackets.size() >= kMaximumIncomingPackets) {
        mIncomingPackets.pop_front();
    }
    mIncomingPackets.push_back(std::move(payload));
}

void OnlineRelayClient::ProcessOutgoingPackets() {
    std::deque<nlohmann::json> pending;
    {
        std::lock_guard<std::mutex> lock(mOutgoingMutex);
        pending.swap(mOutgoingPackets);
    }

    for (const nlohmann::json& packet : pending) {
        Network::SendJsonToRemote(packet);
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

void OnlineRelayClient::SendHandshake() {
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

    Network::SendJsonToRemote(handshake);
}

} // namespace Ocarina4Time
