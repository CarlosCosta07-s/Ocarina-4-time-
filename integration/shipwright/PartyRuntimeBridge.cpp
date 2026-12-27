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
bool sOnlineCapacityRejected = false;
std::string sOnlineRoomCode{};
std::string sOnlineHost{};
std::string sOnlinePlayerName{};
std::uint16_t sOnlinePort = 0U;
std::uint32_t sLocalSnapshotSequence = 0U;
std::uint32_t sOnlineFrameCounter = 0U;
constexpr const char* kOnlineProtocolVersion = "o4t-proto-2";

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

template <typename IntegerType>
bool ReadJsonInteger(const nlohmann::json& value, IntegerType& output) {
    if (!value.is_number_integer()) {
        return false;
    }
    try {
        const std::int64_t number = value.get<std::int64_t>();
        if (number < static_cast<std::int64_t>(std::numeric_limits<IntegerType>::lowest()) ||
            number > static_cast<std::int64_t>(std::numeric_limits<IntegerType>::max())) {
            return false;
        }
        output = static_cast<IntegerType>(number);
        return true;
    } catch (...) {
        return false;
    }
}

bool ReadJsonShortVec3(const nlohmann::json& object, party::ShortVec3& output) {
    if (!object.is_object() || !object.contains("x") || !object.contains("y") || !object.contains("z")) {
        return false;
    }
    return ReadJsonInteger(object["x"], output.x) && ReadJsonInteger(object["y"], output.y) &&
           ReadJsonInteger(object["z"], output.z);
}

bool ParseRemoteVisualState(const nlohmann::json& packet, party::RemotePlayerVisualState& visual) {
    int linkAge = 1;
    if (!packet.contains("linkAge") || !ReadJsonInteger(packet["linkAge"], linkAge) ||
        linkAge < 0 || linkAge > 1) {
        return false;
    }
    visual.linkAge = static_cast<std::uint8_t>(linkAge);

    const auto jointTable = packet.find("jointTable");
    if (jointTable == packet.end() || !jointTable->is_array() ||
        jointTable->size() != party::kRemoteSkeletonLimbCount * 3U) {
        return false;
    }
    for (std::size_t i = 0; i < party::kRemoteSkeletonLimbCount; ++i) {
        if (!ReadJsonInteger((*jointTable)[i * 3U], visual.jointTable[i].x) ||
            !ReadJsonInteger((*jointTable)[i * 3U + 1U], visual.jointTable[i].y) ||
            !ReadJsonInteger((*jointTable)[i * 3U + 2U], visual.jointTable[i].z)) {
            return false;
        }
    }

    if (!packet.contains("prevTransl") ||
        !ReadJsonShortVec3(packet["prevTransl"], visual.previousTranslation) ||
        !packet.contains("upperLimbRot") ||
        !ReadJsonShortVec3(packet["upperLimbRot"], visual.upperLimbRotation)) {
        return false;
    }

    int movementFlags = 0;
    int currentBoots = 0;
    int currentShield = 0;
    int currentTunic = 0;
    int buttonItem0 = 0;
    int itemAction = -1;
    int heldItemAction = -1;
    int modelGroup = 0;
    if (!ReadJsonInteger(packet.value("movementFlags", nlohmann::json{}), movementFlags) ||
        !ReadJsonInteger(packet.value("currentBoots", nlohmann::json{}), currentBoots) ||
        !ReadJsonInteger(packet.value("currentShield", nlohmann::json{}), currentShield) ||
        !ReadJsonInteger(packet.value("currentTunic", nlohmann::json{}), currentTunic) ||
        !ReadJsonInteger(packet.value("buttonItem0", nlohmann::json{}), buttonItem0) ||
        !ReadJsonInteger(packet.value("itemAction", nlohmann::json{}), itemAction) ||
        !ReadJsonInteger(packet.value("heldItemAction", nlohmann::json{}), heldItemAction) ||
        !ReadJsonInteger(packet.value("modelGroup", nlohmann::json{}), modelGroup)) {
        return false;
    }
    if (movementFlags < 0 || movementFlags > 255 || currentBoots < 0 || currentBoots > 255 ||
        currentShield < 0 || currentShield > 255 || currentTunic < 0 || currentTunic > 255 ||
        buttonItem0 < 0 || buttonItem0 > 255 || itemAction < -128 || itemAction > 127 ||
        heldItemAction < -128 || heldItemAction > 127 || modelGroup < 0 || modelGroup > 255) {
        return false;
    }

    visual.movementFlags = static_cast<std::uint8_t>(movementFlags);
    visual.currentBoots = static_cast<std::uint8_t>(currentBoots);
    visual.currentShield = static_cast<std::uint8_t>(currentShield);
    visual.currentTunic = static_cast<std::uint8_t>(currentTunic);
    visual.buttonItem0 = static_cast<std::uint8_t>(buttonItem0);
    visual.itemAction = static_cast<std::int8_t>(itemAction);
    visual.heldItemAction = static_cast<std::int8_t>(heldItemAction);
    visual.modelGroup = static_cast<std::uint8_t>(modelGroup);

    if (!ReadJsonInteger(packet.value("unk_862", nlohmann::json{}), visual.unknown862)) {
        return false;
    }
    visual.unknown85C = ReadJsonFloat(packet, "unk_85C");
    return std::isfinite(visual.unknown85C) && std::fabs(visual.unknown85C) <= 100000.0F;
}

void ResetOnlineState() {
    sOnlineRelay.Disconnect();
    sOnlineStarted = false;
    sOnlineCapacityRejected = false;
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
            std::string(gGitCommitHash) + "-" + kOnlineProtocolVersion);
        sOnlineRoomCode = roomCode;
        sOnlineHost = host;
        sOnlinePort = port;
        sOnlinePlayerName = playerName;
    }

    if (!sOnlineRelay.IsReady()) {
        sOnlineCapacityRejected = false;
        if (sPartyRuntime.GetOnlineSession().IsInRoom()) {
            sPartyRuntime.GetOnlineSession().Reset();
            sRemotePeerIds.fill(0U);
        }
        return;
    }

    const std::uint32_t localPeerId = sOnlineRelay.GetLocalPeerId();
    party::OnlineSession& online = sPartyRuntime.GetOnlineSession();
    if (!sOnlineCapacityRejected &&
        (!online.IsInRoom() || online.GetLocalPeerId() != localPeerId ||
         online.GetRoomCode() != roomCode)) {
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
            const std::string expectedClientVersion =
                std::string(gGitCommitHash) + "-" + kOnlineProtocolVersion;
            for (const nlohmann::json& peer : packet["state"]) {
                if (!peer.is_object() || !peer.value("online", false) ||
                    peer.value("clientVersion", std::string{}) != expectedClientVersion ||
                    peer.value("teamId", std::string{}) != "o4t") {
                    continue;
                }
                const std::uint64_t peerId = peer.value("clientId", std::uint64_t{0});
                if (peerId > 0U && peerId <= std::numeric_limits<std::uint32_t>::max() && peerId != localPeerId) {
                    peers.push_back(static_cast<std::uint32_t>(peerId));
                }
            }
            std::sort(peers.begin(), peers.end());
            peers.erase(std::unique(peers.begin(), peers.end()), peers.end());

            // Anchor does not enforce a room-size limit. Pick the four lowest
            // client IDs (including this client) so every participant uses the
            // same deterministic roster instead of each client selecting a
            // different subset when more than four clients join the room.
            std::vector<std::uint32_t> participants = peers;
            participants.push_back(localPeerId);
            std::sort(participants.begin(), participants.end());
            participants.erase(std::unique(participants.begin(), participants.end()), participants.end());

            const std::size_t admittedCount =
                std::min(participants.size(), static_cast<std::size_t>(party::kMaxLocalPlayers));
            bool localPlayerAdmitted = false;
            std::vector<std::uint32_t> admittedPeers;
            admittedPeers.reserve(admittedCount > 0U ? admittedCount - 1U : 0U);
            for (std::size_t i = 0U; i < admittedCount; ++i) {
                if (participants[i] == localPeerId) {
                    localPlayerAdmitted = true;
                } else {
                    admittedPeers.push_back(participants[i]);
                }
            }

            if (!localPlayerAdmitted) {
                // This client remains connected to Anchor but is outside the
                // deterministic four-player game roster. It must not publish
                // snapshots or keep stale remote avatars alive.
                online.Reset();
                sRemotePeerIds.fill(0U);
                sOnlineCapacityRejected = true;
                continue;
            }

            peers.swap(admittedPeers);
            if (sOnlineCapacityRejected || !online.IsInRoom() ||
                online.GetLocalPeerId() != localPeerId || online.GetRoomCode() != roomCode) {
                sOnlineCapacityRejected = false;
                online.OpenRoom(roomCode, localPeerId, 0U);
                sRemotePeerIds.fill(0U);
            }

            // Preserve existing peer-to-player assignments when the relay broadcasts
            // a roster update. Rebuilding every slot caused avatars to be discarded
            // and recreated whenever an unrelated player joined or left the room.
            for (std::uint8_t playerId = 1U; playerId < party::kMaxLocalPlayers; ++playerId) {
                const std::uint32_t currentPeerId = sRemotePeerIds[playerId];
                if (currentPeerId != 0U &&
                    std::find(peers.begin(), peers.end(), currentPeerId) == peers.end()) {
                    online.RemoveRemotePlayer(playerId, currentPeerId);
                    sRemotePeerIds[playerId] = 0U;
                }
            }

            for (const std::uint32_t peerId : peers) {
                if (std::find(sRemotePeerIds.begin() + 1, sRemotePeerIds.end(), peerId) !=
                    sRemotePeerIds.end()) {
                    continue;
                }

                for (std::uint8_t playerId = 1U; playerId < party::kMaxLocalPlayers; ++playerId) {
                    if (sRemotePeerIds[playerId] != 0U) {
                        continue;
                    }
                    if (online.RegisterRemotePlayer(playerId, peerId) ==
                        party::OnlineSessionResult::Success) {
                        sRemotePeerIds[playerId] = peerId;
                    }
                    break;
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
            if (!ParseRemoteVisualState(packet, snapshot.visual)) {
                continue;
            }
            snapshot.hasVisualState = true;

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
    packet["linkAge"] = gSaveContext.linkAge;

    std::array<int, party::kRemoteSkeletonLimbCount * 3U> jointTable{};
    for (std::size_t i = 0; i < party::kRemoteSkeletonLimbCount; ++i) {
        jointTable[i * 3U] = player->skelAnime.jointTable[i].x;
        jointTable[i * 3U + 1U] = player->skelAnime.jointTable[i].y;
        jointTable[i * 3U + 2U] = player->skelAnime.jointTable[i].z;
    }
    packet["jointTable"] = jointTable;
    packet["prevTransl"] = {
        {"x", player->skelAnime.prevTransl.x},
        {"y", player->skelAnime.prevTransl.y},
        {"z", player->skelAnime.prevTransl.z},
    };
    packet["upperLimbRot"] = {
        {"x", player->upperLimbRot.x},
        {"y", player->upperLimbRot.y},
        {"z", player->upperLimbRot.z},
    };
    packet["movementFlags"] = player->skelAnime.movementFlags;
    packet["currentBoots"] = player->currentBoots;
    packet["currentShield"] = player->currentShield;
    packet["currentTunic"] = player->currentTunic;
    packet["buttonItem0"] = gSaveContext.equips.buttonItems[0];
    packet["itemAction"] = player->itemAction;
    packet["heldItemAction"] = player->heldItemAction;
    packet["modelGroup"] = player->modelGroup;
    packet["unk_862"] = player->unk_862;
    packet["unk_85C"] = player->unk_85C;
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
