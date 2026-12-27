#include "PartyRuntimeBridge.hpp"

#include "CoopAvatarActor.hpp"
#include "OnlineRelayClient.hpp"
#include "party/PartyRuntime.hpp"

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ShipInit.hpp"

#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/controller/controldeck/ControlDeck.h>
#include <ship/Context.h>
#include <ship/window/Window.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <limits>
#include <string>
#include <vector>

extern "C" {
#include "variables.h"
extern PlayState* gPlayState;
}

namespace Ocarina4Time {
namespace {

#define CVAR_PARTY_ENABLED CVAR_ENHANCEMENT("Ocarina4TimeEnabled")
#define CVAR_PARTY_DISPLAY_MODE CVAR_ENHANCEMENT("Ocarina4TimeDisplayMode")
#define CVAR_PARTY_ONLINE_ENABLED CVAR_ENHANCEMENT("Ocarina4TimeOnlineEnabled")
#define CVAR_PARTY_ONLINE_ROOM_CODE CVAR_ENHANCEMENT("Ocarina4TimeOnlineRoomCode")
#define CVAR_PARTY_ONLINE_HOST CVAR_ENHANCEMENT("Ocarina4TimeOnlineHost")
#define CVAR_PARTY_ONLINE_PORT CVAR_ENHANCEMENT("Ocarina4TimeOnlinePort")
#define CVAR_PARTY_ONLINE_PLAYER_NAME CVAR_ENHANCEMENT("Ocarina4TimeOnlinePlayerName")

party::PartyRuntime sPartyRuntime{};
OnlineRelayClient sOnlineRelay{};
std::array<std::uint32_t, party::kMaxLocalPlayers> sRemotePeerIds{};
bool sWasEnabled = false;
bool sOnlineStarted = false;
std::string sOnlineRoomCode{};
std::string sOnlineHost{};
std::string sOnlinePlayerName{};
std::uint16_t sOnlinePort = 0U;
std::uint32_t sLocalSnapshotSequence = 0U;
std::uint32_t sOnlineFrameCounter = 0U;

std::uint64_t MonotonicMilliseconds() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

bool IsValidOnlineRoomCode(const std::string& roomCode) {
    return roomCode.size() >= 4U && roomCode.size() <= 32U &&
           std::all_of(roomCode.begin(), roomCode.end(), [](unsigned char character) {
               return (character >= 'a' && character <= 'z') ||
                      (character >= 'A' && character <= 'Z') ||
                      (character >= '0' && character <= '9') || character == '-' || character == '_';
           });
}

float ReadJsonFloat(const nlohmann::json& object, const char* key, float fallback = 0.0F) {
    if (!object.is_object()) {
        return fallback;
    }
    const auto value = object.find(key);
    if (value == object.end() || !value->is_number()) {
        return fallback;
    }
    try {
        return value->get<float>();
    } catch (...) {
        return fallback;
    }
}

void ResetOnlineState() {
    sOnlineRelay.Disconnect();
    sOnlineStarted = false;
    sOnlineRoomCode.clear();
    sOnlineHost.clear();
    sOnlinePlayerName.clear();
    sOnlinePort = 0U;
    sRemotePeerIds.fill(0U);
    sLocalSnapshotSequence = 0U;
    sOnlineFrameCounter = 0U;
    sPartyRuntime.GetOnlineSession().Reset();
}

void UpdateOnlineRelay() {
    const bool enabled = CVarGetInteger(CVAR_PARTY_ONLINE_ENABLED, 0) != 0;
    const std::string roomCode = CVarGetString(CVAR_PARTY_ONLINE_ROOM_CODE, "");
    const std::string host = CVarGetString(CVAR_PARTY_ONLINE_HOST, "anchor.hm64.org");
    const auto portValue = CVarGetInteger(CVAR_PARTY_ONLINE_PORT, 43383);
    const auto port = static_cast<std::uint16_t>(std::clamp(portValue, 1, 65535));
    const std::string playerName = CVarGetString(CVAR_PARTY_ONLINE_PLAYER_NAME, "Player");

    if (!enabled || !IsValidOnlineRoomCode(roomCode)) {
        if (sOnlineStarted || sPartyRuntime.GetOnlineSession().IsInRoom()) {
            ResetOnlineState();
        }
        return;
    }

    if (!sOnlineStarted || sOnlineRoomCode != roomCode || sOnlineHost != host ||
        sOnlinePort != port || sOnlinePlayerName != playerName) {
        ResetOnlineState();
        sOnlineStarted = sOnlineRelay.Connect(
            host, port, roomCode, playerName,
            std::string(gGitCommitHash));
        sOnlineRoomCode = roomCode;
        sOnlineHost = host;
        sOnlinePort = port;
        sOnlinePlayerName = playerName;
    }

    if (!sOnlineRelay.IsReady()) {
        if (sPartyRuntime.GetOnlineSession().IsInRoom()) {
            sPartyRuntime.GetOnlineSession().Reset();
            sRemotePeerIds.fill(0U);
        }
        return;
    }

    const std::uint32_t localPeerId = sOnlineRelay.GetLocalPeerId();
    party::OnlineSession& online = sPartyRuntime.GetOnlineSession();
    if (!online.IsInRoom() || online.GetLocalPeerId() != localPeerId ||
        online.GetRoomCode() != roomCode) {
        online.OpenRoom(roomCode, localPeerId, 0U);
        sRemotePeerIds.fill(0U);
    }

    for (const nlohmann::json& packet : sOnlineRelay.DrainIncoming()) {
        try {
            if (!packet.is_object()) {
                continue;
            }
            const std::string type = packet.value("type", std::string{});
        if (type == "ALL_CLIENT_STATE" && packet.contains("state") && packet["state"].is_array()) {
            std::vector<std::uint32_t> peers;
            for (const nlohmann::json& peer : packet["state"]) {
                if (!peer.is_object() || !peer.value("online", false)) {
                    continue;
                }
                const std::uint64_t peerId = peer.value("clientId", std::uint64_t{0});
                if (peerId > 0U && peerId <= std::numeric_limits<std::uint32_t>::max() && peerId != localPeerId) {
                    peers.push_back(static_cast<std::uint32_t>(peerId));
                }
            }
            std::sort(peers.begin(), peers.end());
            peers.erase(std::unique(peers.begin(), peers.end()), peers.end());
            if (peers.size() > party::kMaxLocalPlayers - 1U) {
                peers.resize(party::kMaxLocalPlayers - 1U);
            }

            for (std::uint8_t playerId = 1U; playerId < party::kMaxLocalPlayers; ++playerId) {
                if (sRemotePeerIds[playerId] != 0U) {
                    online.RemoveRemotePlayer(playerId, sRemotePeerIds[playerId]);
                }
                sRemotePeerIds[playerId] = 0U;
            }
            for (std::size_t i = 0; i < peers.size(); ++i) {
                const auto playerId = static_cast<std::uint8_t>(i + 1U);
                const std::uint32_t peerId = peers[i];
                if (online.RegisterRemotePlayer(playerId, peerId) == party::OnlineSessionResult::Success) {
                    sRemotePeerIds[playerId] = peerId;
                }
            }
        } else if (type == "O4T_PLAYER_STATE" && gPlayState != nullptr) {
            const std::uint32_t peerId = packet.value("clientId", 0U);
            std::uint8_t playerId = 0xFFU;
            for (std::uint8_t i = 1U; i < party::kMaxLocalPlayers; ++i) {
                if (sRemotePeerIds[i] == peerId && peerId != 0U) {
                    playerId = i;
                    break;
                }
            }
            if (playerId == 0xFFU) {
                continue;
            }

            party::OnlinePlayerSnapshot snapshot{};
            snapshot.peerId = peerId;
            snapshot.playerId = playerId;
            snapshot.sequence = packet.value("sequence", 0U);
            snapshot.sceneId = packet.value("sceneId", static_cast<std::uint16_t>(0));
            snapshot.roomId = packet.value("roomId", static_cast<std::int16_t>(-1));
            snapshot.entranceIndex = packet.value("entranceIndex", 0U);

            const nlohmann::json position = packet.value("position", nlohmann::json::object());
            const nlohmann::json velocity = packet.value("velocity", nlohmann::json::object());
            const nlohmann::json facing = packet.value("facing", nlohmann::json::object());
            snapshot.player.position = {
                ReadJsonFloat(position, "x"), ReadJsonFloat(position, "y"), ReadJsonFloat(position, "z")};
            snapshot.player.velocity = {
                ReadJsonFloat(velocity, "x"), ReadJsonFloat(velocity, "y"), ReadJsonFloat(velocity, "z")};
            snapshot.player.facingX = ReadJsonFloat(facing, "x");
            snapshot.player.facingZ = ReadJsonFloat(facing, "z");
            snapshot.player.motion = party::PlayerMotion::Free;

            const auto currentScene = static_cast<std::uint16_t>(gPlayState->sceneNum);
            const auto currentRoom = static_cast<std::int16_t>(gPlayState->roomCtx.curRoom.num);
            if (snapshot.sceneId != currentScene || snapshot.roomId != currentRoom) {
                const party::RemotePlayer* current = online.GetRemotePlayer(playerId);
                if (current != nullptr && current->hasSnapshot) {
                    online.RemoveRemotePlayer(playerId, peerId);
                    online.RegisterRemotePlayer(playerId, peerId);
                }
                continue;
            }
            online.ApplyRemoteSnapshot(snapshot, MonotonicMilliseconds());
        }
        } catch (...) {
            // Malformed or incompatible relay messages must not escape into the game thread.
            continue;
        }
    }

    const std::uint8_t expiredMask = online.ExpireRemotePlayers(MonotonicMilliseconds());
    for (std::uint8_t playerId = 1U; playerId < party::kMaxLocalPlayers; ++playerId) {
        if ((expiredMask & static_cast<std::uint8_t>(1U << playerId)) != 0U &&
            sRemotePeerIds[playerId] != 0U) {
            online.RegisterRemotePlayer(playerId, sRemotePeerIds[playerId]);
        }
    }
}

void SendLocalOnlineState() {
    if (!sOnlineRelay.IsReady() || !sPartyRuntime.GetOnlineSession().IsInRoom() ||
        gPlayState == nullptr || ++sOnlineFrameCounter % 2U != 0U) {
        return;
    }

    Player* player = GET_PLAYER(gPlayState);
    if (player == nullptr) {
        return;
    }

    const float yaw = static_cast<float>(player->actor.shape.rot.y) *
                      (3.14159265358979323846F / 32768.0F);
    const float facingX = std::sin(yaw);
    const float facingZ = std::cos(yaw);
    const float speed = player->actor.speedXZ;

    nlohmann::json packet;
    packet["type"] = "O4T_PLAYER_STATE";
    packet["playerId"] = 0;
    packet["sequence"] = ++sLocalSnapshotSequence;
    packet["sceneId"] = gPlayState->sceneNum;
    packet["roomId"] = gPlayState->roomCtx.curRoom.num;
    packet["entranceIndex"] = gSaveContext.entranceIndex;
    packet["position"] = {
        {"x", player->actor.world.pos.x},
        {"y", player->actor.world.pos.y},
        {"z", player->actor.world.pos.z},
    };
    packet["velocity"] = {
        {"x", facingX * speed},
        {"y", player->actor.velocity.y},
        {"z", facingZ * speed},
    };
    packet["facing"] = {{"x", facingX}, {"z", facingZ}};
    packet["motion"] = static_cast<std::uint8_t>(party::PlayerMotion::Free);
    sOnlineRelay.SendPacket(std::move(packet));
}

void ResetAndRemoveAvatars() {
    ResetOnlineState();
    sPartyRuntime.Reset();
    if (gPlayState != nullptr) {
        CoopAvatarActor_Sync(gPlayState, sPartyRuntime);
    }
}

void TickPartyRuntime() {
    const bool enabled = CVarGetInteger(CVAR_PARTY_ENABLED, 0) != 0;
    if (!enabled) {
        if (sWasEnabled) {
            ResetAndRemoveAvatars();
        }
        sWasEnabled = false;
        return;
    }

    sWasEnabled = true;

    if (!GameInteractor::IsSaveLoaded()) {
        ResetAndRemoveAvatars();
        return;
    }

    Ship::Context* context = Ship::Context::GetRawInstance();
    if (context == nullptr) {
        ResetAndRemoveAvatars();
        return;
    }

    const auto baseControlDeck = context->GetControlDeck();
    const auto controlDeck = std::dynamic_pointer_cast<LUS::ControlDeck>(baseControlDeck);
    if (controlDeck == nullptr) {
        ResetAndRemoveAvatars();
        return;
    }

    const auto window = context->GetWindow();
    const int outputWidth = window != nullptr ? static_cast<int>(window->GetWidth()) : 0;
    const int outputHeight = window != nullptr ? static_cast<int>(window->GetHeight()) : 0;

    const bool singleScreen = CVarGetInteger(CVAR_PARTY_DISPLAY_MODE, 0) != 0;
    sPartyRuntime.SetDisplayMode(singleScreen ? party::DisplayMode::SingleScreen
                                               : party::DisplayMode::SplitScreen);

    UpdateOnlineRelay();

    // Publish world-space actor positions first; the runtime uses those positions
    // to select nearby players for grab/carry/toss actions.
    CoopAvatarActor_Sync(gPlayState, sPartyRuntime);

    // The game update is frame-based; 60 Hz is the native simulation baseline.
    // This hook runs at the end of the current game update, so secondary-player
    // input is consumed by the next actor update (at most one frame later).
    sPartyRuntime.Tick(*controlDeck, outputWidth, outputHeight, 1.0F / 60.0F);
    SendLocalOnlineState();
    CoopAvatarActor_Sync(gPlayState, sPartyRuntime);
}

void RegisterHooks() {
    COND_HOOK(OnGameFrameUpdate, true, []() { TickPartyRuntime(); });
}

} // namespace

void RegisterPartyRuntimeBridge() {
    RegisterHooks();
}

} // namespace Ocarina4Time

static RegisterShipInitFunc sPartyRuntimeBridgeInit(
    Ocarina4Time::RegisterPartyRuntimeBridge,
    {CVAR_PARTY_ENABLED, CVAR_PARTY_DISPLAY_MODE, CVAR_PARTY_ONLINE_ENABLED,
     CVAR_PARTY_ONLINE_ROOM_CODE, CVAR_PARTY_ONLINE_HOST, CVAR_PARTY_ONLINE_PORT,
     CVAR_PARTY_ONLINE_PLAYER_NAME});
