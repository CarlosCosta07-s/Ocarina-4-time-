#include "PartyRuntimeBridge.hpp"

#include "CoopAvatarActor.hpp"
#include "InGameCharacterMenu.hpp"
#include "OnlineRelayClient.hpp"
#include "party/PartyRuntime.hpp"

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ShipInit.hpp"

#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/controller/controldeck/ControlDeck.h>
#include <ship/Context.h>
#include <ship/window/Window.h>

#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <atomic>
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
#define CVAR_PARTY_CUSTOMIZATION_ENABLED CVAR_ENHANCEMENT("Ocarina4TimeCustomizationEnabled")
#define CVAR_PARTY_PLAYER1_TUNIC CVAR_ENHANCEMENT("Ocarina4TimePlayer1Tunic")
#define CVAR_PARTY_PLAYER2_TUNIC CVAR_ENHANCEMENT("Ocarina4TimePlayer2Tunic")
#define CVAR_PARTY_PLAYER3_TUNIC CVAR_ENHANCEMENT("Ocarina4TimePlayer3Tunic")
#define CVAR_PARTY_PLAYER4_TUNIC CVAR_ENHANCEMENT("Ocarina4TimePlayer4Tunic")

party::PartyRuntime sPartyRuntime{};
OnlineRelayClient sOnlineRelay{};
std::array<std::uint32_t, party::kMaxLocalPlayers> sRemotePeerIds{};
std::array<std::string, party::kMaxLocalPlayers> sRemotePlayerNames{};
bool sWasEnabled = false;
bool sOnlineStarted = false;
std::atomic<bool> sOnlineCapacityRejected{false};
std::atomic<std::uint8_t> sOnlineParticipantCount{0U};
std::string sOnlineStatusMessage{};
std::string sOnlineRoomCode{};
std::string sOnlineHost{};
std::string sOnlinePlayerName{};
std::uint16_t sOnlinePort = 0U;
std::uint32_t sLocalSnapshotSequence = 0U;
std::uint32_t sOnlineFrameCounter = 0U;
constexpr const char* kOnlineProtocolVersion = "o4t-proto-4";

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

std::string ReadOnlinePlayerName(const nlohmann::json& peer, std::uint8_t playerId) {
    std::string name;
    const auto nameValue = peer.find("name");
    if (nameValue != peer.end() && nameValue->is_string()) {
        name = nameValue->get<std::string>();
    }

    for (char& character : name) {
        const auto byte = static_cast<unsigned char>(character);
        if (byte < 0x20U || byte == 0x7FU) {
            character = ' ';
        }
    }

    if (name.find_first_not_of(' ') == std::string::npos) {
        name = "Player " + std::to_string(static_cast<unsigned>(playerId) + 1U);
    }

    // Keep labels compact and avoid truncating a multi-byte UTF-8 character.
    constexpr std::size_t kMaximumDisplayedNameBytes = 48U;
    if (name.size() > kMaximumDisplayedNameBytes) {
        std::size_t length = kMaximumDisplayedNameBytes;
        while (length > 0U &&
               (static_cast<unsigned char>(name[length]) & 0xC0U) == 0x80U) {
            --length;
        }
        name.resize(length);
    }
    return name;
}

void ClearRemotePlayerNames() {
    for (std::string& name : sRemotePlayerNames) {
        name.clear();
    }
}

int GetPlayerTunicOverride(std::uint8_t playerId) {
    switch (playerId) {
        case 0U: return CVarGetInteger(CVAR_PARTY_PLAYER1_TUNIC, -1);
        case 1U: return CVarGetInteger(CVAR_PARTY_PLAYER2_TUNIC, -1);
        case 2U: return CVarGetInteger(CVAR_PARTY_PLAYER3_TUNIC, -1);
        case 3U: return CVarGetInteger(CVAR_PARTY_PLAYER4_TUNIC, -1);
        default: return -1;
    }
}

std::array<std::int8_t, party::kMaxLocalPlayers> GetAppearanceTunicOverrides() {
    std::array<std::int8_t, party::kMaxLocalPlayers> overrides{};
    overrides.fill(-1);
    if (CVarGetInteger(CVAR_PARTY_CUSTOMIZATION_ENABLED, 0) == 0) {
        return overrides;
    }

    for (std::uint8_t playerId = 0U; playerId < party::kMaxLocalPlayers; ++playerId) {
        const int value = GetPlayerTunicOverride(playerId);
        overrides[playerId] = static_cast<std::int8_t>(std::clamp(value, -1, 2));
    }
    return overrides;
}

bool ReadJsonFloat(const nlohmann::json& object, const char* key, float& output) {
    if (!object.is_object()) {
        return false;
    }
    const auto value = object.find(key);
    if (value == object.end() || !value->is_number()) {
        return false;
    }
    try {
        const float parsed = value->get<float>();
        if (!std::isfinite(parsed)) {
            return false;
        }
        output = parsed;
        return true;
    } catch (...) {
        return false;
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
    if (!ReadJsonFloat(packet, "unk_85C", visual.unknown85C)) {
        return false;
    }
    return std::fabs(visual.unknown85C) <= 100000.0F;
}

void ResetOnlineState() {
    sOnlineRelay.Disconnect();
    sOnlineStarted = false;
    sOnlineCapacityRejected = false;
    sOnlineParticipantCount = 0U;
    sOnlineStatusMessage.clear();
    sOnlineRoomCode.clear();
    sOnlineHost.clear();
    sOnlinePlayerName.clear();
    sOnlinePort = 0U;
    sRemotePeerIds.fill(0U);
    ClearRemotePlayerNames();
    sLocalSnapshotSequence = 0U;
    sOnlineFrameCounter = 0U;
    sPartyRuntime.GetOnlineSession().Reset();
}

void UpdateOnlineRelay() {
    const bool enabled = CVarGetInteger(CVAR_PARTY_ONLINE_ENABLED, 0) != 0;
    const std::string roomCode = CVarGetString(CVAR_PARTY_ONLINE_ROOM_CODE, "");
    const std::string host = CVarGetString(CVAR_PARTY_ONLINE_HOST, "anchor.hm64.org");
    const auto portValue = CVarGetInteger(CVAR_PARTY_ONLINE_PORT, 43383);
    const std::string playerName = CVarGetString(CVAR_PARTY_ONLINE_PLAYER_NAME, "Player");

    if (!enabled || !IsValidOnlineRoomCode(roomCode) || host.empty() ||
        portValue < 1 || portValue > 65535) {
        if (sOnlineStarted || sPartyRuntime.GetOnlineSession().IsInRoom()) {
            ResetOnlineState();
        }
        return;
    }

    if (!sOnlineStarted || sOnlineRoomCode != roomCode || sOnlineHost != host ||
        sOnlinePort != static_cast<std::uint16_t>(portValue) || sOnlinePlayerName != playerName) {
        ResetOnlineState();
        sOnlineStarted = sOnlineRelay.Connect(
            host, static_cast<std::uint16_t>(portValue), roomCode, playerName,
            std::string(gGitCommitHash) + "-" + kOnlineProtocolVersion);
        sOnlineRoomCode = roomCode;
        sOnlineHost = host;
        sOnlinePort = static_cast<std::uint16_t>(portValue);
        sOnlinePlayerName = playerName;
    }

    // Consume connection notices before checking readiness: DISABLE_ANCHOR
    // marks the transport unready before its packet reaches the game thread.
    const std::vector<nlohmann::json> incomingPackets = sOnlineRelay.DrainIncoming();
    for (const nlohmann::json& packet : incomingPackets) {
        if (!packet.is_object()) {
            continue;
        }
        const auto typeValue = packet.find("type");
        if (typeValue == packet.end() || !typeValue->is_string()) {
            continue;
        }
        const std::string type = typeValue->get<std::string>();
        if (type == "SERVER_MESSAGE" && packet.contains("message") && packet["message"].is_string()) {
            sOnlineStatusMessage = packet["message"].get<std::string>();
            if (sOnlineStatusMessage.size() > 512U) {
                sOnlineStatusMessage.resize(512U);
            }
        } else if (type == "DISABLE_ANCHOR") {
            if (sOnlineStatusMessage.empty()) {
                sOnlineStatusMessage = "Anchor disabled this connection.";
            }
        } else if (type == "ALL_CLIENT_STATE" &&
                   sOnlineStatusMessage == "Anchor disabled this connection.") {
            // A fresh room roster after reconnect means the old disable notice
            // is no longer the current connection state.
            sOnlineStatusMessage.clear();
        }
    }

    if (!sOnlineRelay.IsReady()) {
        sOnlineCapacityRejected = false;
        sOnlineParticipantCount = 0U;
        if (sPartyRuntime.GetOnlineSession().IsInRoom()) {
            sPartyRuntime.GetOnlineSession().Reset();
            sRemotePeerIds.fill(0U);
            ClearRemotePlayerNames();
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

    for (const nlohmann::json& packet : incomingPackets) {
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

            // Anchor does not enforce a room-size limit. The core chooses a
            // deterministic four-client roster so all active clients see the
            // same participants rather than selecting different subsets.
            const party::OnlineRosterSelection roster = party::SelectOnlineRoster(peers, localPeerId);
            if (!roster.localPlayerAdmitted) {
                // This client remains connected to Anchor but is outside the
                // active game roster. It must not publish snapshots or keep
                // stale remote avatars alive.
                if (!sOnlineCapacityRejected) {
                    SPDLOG_WARN("[Ocarina4Time] Online room is full; only the four earliest "
                                "Anchor client IDs can join the game session.");
                }
                online.Reset();
                sRemotePeerIds.fill(0U);
                ClearRemotePlayerNames();
                sOnlineCapacityRejected = true;
                sOnlineParticipantCount = 0U;
                continue;
            }

            peers = roster.remotePeerIds;
            if (sOnlineCapacityRejected || !online.IsInRoom() ||
                online.GetLocalPeerId() != localPeerId || online.GetRoomCode() != roomCode) {
                if (sOnlineCapacityRejected) {
                    SPDLOG_INFO("[Ocarina4Time] This client has been admitted to the online game roster.");
                }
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
                    sRemotePlayerNames[playerId].clear();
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

            // The Anchor roster carries each participant's display name. Match
            // names by peer ID so stable player slots do not inherit another
            // participant's label when someone joins or leaves the room.
            for (std::uint8_t playerId = 1U; playerId < party::kMaxLocalPlayers; ++playerId) {
                const std::uint32_t peerId = sRemotePeerIds[playerId];
                if (peerId == 0U) {
                    sRemotePlayerNames[playerId].clear();
                    continue;
                }

                const auto peer = std::find_if(packet["state"].begin(), packet["state"].end(),
                    [peerId](const nlohmann::json& candidate) {
                        return candidate.is_object() &&
                               candidate.value("clientId", std::uint64_t{0}) == peerId;
                    });
                if (peer != packet["state"].end()) {
                    sRemotePlayerNames[playerId] = ReadOnlinePlayerName(*peer, playerId);
                } else if (sRemotePlayerNames[playerId].empty()) {
                    sRemotePlayerNames[playerId] =
                        "Player " + std::to_string(static_cast<unsigned>(playerId) + 1U);
                }
            }
        } else if (type == "O4T_PLAYER_STATE" && gPlayState != nullptr) {
            // Anchor's generic relay broadcasts unknown packet types to the room,
            // excluding the sender. One O4T packet therefore serves every peer;
            // there is no per-recipient copy of the large skeleton snapshot.
            const std::uint32_t peerId = packet.value("clientId", 0U);
            if (peerId == 0U || peerId == sOnlineRelay.GetLocalPeerId()) {
                continue;
            }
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

            int motion = -1;
            if (!ReadJsonInteger(packet.value("o4tSequence", nlohmann::json{}), snapshot.sequence) ||
                !ReadJsonInteger(packet.value("sceneNum", nlohmann::json{}), snapshot.sceneId) ||
                !ReadJsonInteger(packet.value("o4tRoomId", nlohmann::json{}), snapshot.roomId) ||
                !ReadJsonInteger(packet.value("entranceIndex", nlohmann::json{}), snapshot.entranceIndex) ||
                !ReadJsonInteger(packet.value("o4tMotion", nlohmann::json{}), motion) ||
                motion != static_cast<int>(party::PlayerMotion::Free)) {
                continue;
            }

            const auto posRot = packet.find("posRot");
            if (posRot == packet.end() || !posRot->is_object() ||
                !posRot->contains("pos") || !posRot->contains("rot") ||
                !(*posRot)["pos"].is_object() || !(*posRot)["rot"].is_object()) {
                continue;
            }
            const auto velocity = packet.find("o4tVelocity");
            const auto facing = packet.find("o4tFacing");
            if (velocity == packet.end() || facing == packet.end() ||
                !velocity->is_object() || !facing->is_object() ||
                !ReadJsonFloat((*posRot)["pos"], "x", snapshot.player.position.x) ||
                !ReadJsonFloat((*posRot)["pos"], "y", snapshot.player.position.y) ||
                !ReadJsonFloat((*posRot)["pos"], "z", snapshot.player.position.z) ||
                !ReadJsonFloat(*velocity, "x", snapshot.player.velocity.x) ||
                !ReadJsonFloat(*velocity, "y", snapshot.player.velocity.y) ||
                !ReadJsonFloat(*velocity, "z", snapshot.player.velocity.z) ||
                !ReadJsonFloat(*facing, "x", snapshot.player.facingX) ||
                !ReadJsonFloat(*facing, "z", snapshot.player.facingZ)) {
                continue;
            }

            snapshot.player.motion = static_cast<party::PlayerMotion>(motion);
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
    sOnlineParticipantCount = online.GetParticipantCount();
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

    bool hasRecipient = false;
    for (std::uint8_t playerId = 1U; playerId < party::kMaxLocalPlayers; ++playerId) {
        hasRecipient = hasRecipient || sRemotePeerIds[playerId] != 0U;
    }
    if (!hasRecipient) {
        return;
    }

    const float yaw = static_cast<float>(player->actor.shape.rot.y) *
                      (3.14159265358979323846F / 32768.0F);
    const float facingX = std::sin(yaw);
    const float facingZ = std::cos(yaw);
    const float speed = player->actor.speedXZ;

    nlohmann::json packet;
    packet["type"] = "O4T_PLAYER_STATE";
    packet["sceneNum"] = gPlayState->sceneNum;
    packet["entranceIndex"] = gSaveContext.entranceIndex;
    packet["linkAge"] = gSaveContext.linkAge;
    packet["posRot"] = {
        {"pos", {
            {"x", player->actor.world.pos.x},
            {"y", player->actor.world.pos.y},
            {"z", player->actor.world.pos.z},
        }},
        {"rot", {
            {"x", player->actor.shape.rot.x},
            {"y", player->actor.shape.rot.y},
            {"z", player->actor.shape.rot.z},
        }},
    };
    packet["o4tRoomId"] = gPlayState->roomCtx.curRoom.num;
    packet["o4tSequence"] = ++sLocalSnapshotSequence;
    packet["o4tMotion"] = static_cast<std::uint8_t>(party::PlayerMotion::Free);
    packet["o4tVelocity"] = {
        {"x", facingX * speed},
        {"y", player->actor.velocity.y},
        {"z", facingZ * speed},
    };
    packet["o4tFacing"] = {{"x", facingX}, {"z", facingZ}};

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
    const int selectedTunic = CVarGetInteger(CVAR_PARTY_CUSTOMIZATION_ENABLED, 0) != 0
                                  ? GetPlayerTunicOverride(0U)
                                  : -1;
    packet["currentTunic"] = selectedTunic >= 0 && selectedTunic <= 2
                                 ? selectedTunic
                                 : player->currentTunic;
    packet["buttonItem0"] = gSaveContext.equips.buttonItems[0];
    packet["itemAction"] = player->itemAction;
    packet["heldItemAction"] = player->heldItemAction;
    packet["modelGroup"] = player->modelGroup;
    packet["unk_862"] = player->unk_862;
    packet["unk_85C"] = player->unk_85C;

    // Anchor broadcasts unknown packet types to every other client in the
    // room. Send the large skeleton snapshot once rather than duplicating it
    // for each remote participant.
    sOnlineRelay.SendPacket(std::move(packet));
}

void ResetAndRemoveAvatars() {
    ResetOnlineState();
    CoopAvatarActor_ResetMainPlayerInteraction(gPlayState);
    sPartyRuntime.Reset();
    if (gPlayState != nullptr) {
        CoopAvatarActor_Sync(gPlayState, sPartyRuntime);
    }
}

void TickPartyRuntime() {
    // The online toggle also activates the shared party runtime. This keeps
    // saved configurations working even before the settings panel is opened.
    const bool enabled = CVarGetInteger(CVAR_PARTY_ENABLED, 0) != 0 ||
                        CVarGetInteger(CVAR_PARTY_ONLINE_ENABLED, 0) != 0;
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

    // Reserve secondary local controller ports as soon as online mode is
    // toggled on, even while the room code or server settings are incomplete.
    const bool onlineRequested = CVarGetInteger(CVAR_PARTY_ONLINE_ENABLED, 0) != 0;
    sPartyRuntime.SetOnlineControlsReserved(onlineRequested);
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
    COND_HOOK(OnGameFrameUpdate, true, []() {
        if (gPlayState == nullptr ||
            (gPlayState->pauseCtx.state == 0 && gPlayState->pauseCtx.debugState == 0)) {
            ResetInGameCharacterMenu();
        }
        TickPartyRuntime();
    });
    COND_HOOK(OnPlayDrawBegin, true, []() {
        CoopAvatarActor_BeginAppearanceDraw(gPlayState, GetAppearanceTunicOverrides());
    });
    COND_HOOK(OnPlayDrawEnd, true, []() {
        CoopAvatarActor_EndAppearanceDraw(gPlayState);
    });
    COND_HOOK(OnKaleidoscopeUpdate, true, [](std::int16_t inDungeonScene) {
        (void)inDungeonScene;
        UpdateInGameCharacterMenu(gPlayState);
    });
    COND_HOOK(OnPauseMenuDraw, true, []() {
        DrawInGameCharacterMenu(gPlayState);
    });
    COND_HOOK(OnPlayDestroy, true, []() {
        CoopAvatarActor_ResetAppearanceDraw();
        ResetInGameCharacterMenu();
    });
    COND_HOOK(OnPlayerUpdate, true, []() {
        if (sWasEnabled && CVarGetInteger(CVAR_PARTY_ENABLED, 0) != 0) {
            CoopAvatarActor_UpdateMainPlayerInteraction(gPlayState, sPartyRuntime);
        }
    });
}

} // namespace

void RegisterPartyRuntimeBridge() {
    // ShipInit::Init is also invoked when the menu edits one of this bridge's
    // CVars. Keep hook registration idempotent to avoid accumulating duplicate
    // frame/player callbacks after changing settings at runtime.
    static bool hooksRegistered = false;
    if (hooksRegistered) {
        return;
    }
    hooksRegistered = true;
    RegisterHooks();
}

bool IsOnlineConnected() {
    return sOnlineRelay.IsConnected();
}

bool IsOnlineReady() {
    return sOnlineRelay.IsReady();
}

bool IsOnlineCapacityRejected() {
    return sOnlineCapacityRejected.load();
}

std::uint32_t GetOnlinePeerId() {
    return sOnlineRelay.GetLocalPeerId();
}

std::uint8_t GetOnlineParticipantCount() {
    return sOnlineParticipantCount.load();
}

std::string GetOnlineStatusMessage() {
    return sOnlineStatusMessage;
}

std::uint32_t GetOnlinePlayerPeerId(std::uint8_t playerId) {
    if (playerId == 0U) {
        return sOnlineRelay.GetLocalPeerId();
    }
    return playerId < party::kMaxLocalPlayers ? sRemotePeerIds[playerId] : 0U;
}

std::string GetOnlinePlayerName(std::uint8_t playerId) {
    if (playerId == 0U) {
        return sOnlinePlayerName.empty() ? "Player 1" : sOnlinePlayerName;
    }
    return playerId < party::kMaxLocalPlayers ? sRemotePlayerNames[playerId] : std::string{};
}

} // namespace Ocarina4Time

static RegisterShipInitFunc sPartyRuntimeBridgeInit(
    Ocarina4Time::RegisterPartyRuntimeBridge,
    {CVAR_PARTY_ENABLED, CVAR_PARTY_DISPLAY_MODE, CVAR_PARTY_ONLINE_ENABLED,
     CVAR_PARTY_ONLINE_ROOM_CODE, CVAR_PARTY_ONLINE_HOST, CVAR_PARTY_ONLINE_PORT,
     CVAR_PARTY_ONLINE_PLAYER_NAME, CVAR_PARTY_CUSTOMIZATION_ENABLED,
     CVAR_PARTY_PLAYER1_TUNIC, CVAR_PARTY_PLAYER2_TUNIC,
     CVAR_PARTY_PLAYER3_TUNIC, CVAR_PARTY_PLAYER4_TUNIC});
