#include "CoopAvatarActor.hpp"

#include "party/ShipwrightMovementAdapter.hpp"
#include "soh/ActorDB.h"
#include "objects/gameplay_keep/gameplay_keep.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <chrono>

extern "C" {
#include "macros.h"
#include "variables.h"
#include "functions.h"

void Player_UseItem(PlayState* play, Player* player, s32 item);
void Player_Draw(Actor* actor, PlayState* play);
}

namespace Ocarina4Time {
namespace {

constexpr float kPi = 3.14159265358979323846F;
constexpr float kSpawnRadius = 70.0F;
constexpr float kAccelerationPerFrame = 0.65F;
constexpr std::uint8_t kFirstSecondaryPlayer = 1U;

int sCoopAvatarActorId = -1;
std::array<party::PlayerFrameInput, party::kMaxLocalPlayers> sInputs{};
std::array<float, party::kMaxLocalPlayers> sCameraYaw{};
std::array<bool, party::kMaxLocalPlayers> sInputReady{};
std::array<party::PlayerMotion, party::kMaxLocalPlayers> sLastMotion{};
std::array<std::int8_t, party::kMaxLocalPlayers> sAvatarAge{{-1, -1, -1, -1}};
std::array<bool, party::kMaxLocalPlayers> sAvatarWasRemote{};
std::array<Player*, party::kMaxLocalPlayers> sAppearanceDrawPlayers{};
std::array<s8, party::kMaxLocalPlayers> sAppearanceOriginalTunics{};
bool sAppearanceDrawActive = false;
PlayState* sAppearanceDrawPlay = nullptr;

enum class AvatarAnimationMode : std::uint8_t {
    Idle,
    Walk,
    Run,
};

std::array<LinkAnimationHeader*, party::kMaxLocalPlayers> sAvatarIdleAnimations{};
std::array<AvatarAnimationMode, party::kMaxLocalPlayers> sAvatarAnimationModes{};
std::array<std::array<Vec3s, party::kRemoteSkeletonLimbCount>, party::kMaxLocalPlayers>
    sRemoteJointTables{};
std::array<std::chrono::steady_clock::time_point, party::kMaxLocalPlayers> sRemoteLastUpdate{};
std::array<bool, party::kMaxLocalPlayers> sRemoteHasUpdate{};
float sMainPlayerPreviousGravity = -1.0F;
bool sMainPlayerHasSavedGravity = false;
party::PlayerContextRegistry* sPlayerContexts = nullptr;

void CoopAvatarActor_Init(Actor* actor, PlayState* play);
void CoopAvatarActor_Destroy(Actor* actor, PlayState* play);
void CoopAvatarActor_Update(Actor* actor, PlayState* play);
void CoopAvatarActor_Draw(Actor* actor, PlayState* play);

float Approach(float current, float target, float maximumDelta) {
    const float difference = target - current;
    return current + std::clamp(difference, -maximumDelta, maximumDelta);
}

std::uint8_t GetPlayerId(const Actor* actor) {
    if (actor == nullptr || actor->params < 0 ||
        actor->params >= static_cast<s16>(party::kMaxLocalPlayers)) {
        return 0xFFU;
    }
    return static_cast<std::uint8_t>(actor->params);
}

Actor* FindAvatar(PlayState* play, std::uint8_t playerId) {
    if (play == nullptr || sCoopAvatarActorId < 0) {
        return nullptr;
    }

    Actor* actor = play->actorCtx.actorLists[ACTORCAT_NPC].head;
    while (actor != nullptr) {
        if (actor->id == sCoopAvatarActorId && GetPlayerId(actor) == playerId) {
            return actor;
        }
        actor = actor->next;
    }
    return nullptr;
}

Actor* FindPlayerActor(PlayState* play, std::uint8_t playerId) {
    if (playerId == 0U) {
        Player* mainPlayer = play != nullptr ? GET_PLAYER(play) : nullptr;
        return mainPlayer != nullptr ? &mainPlayer->actor : nullptr;
    }
    return FindAvatar(play, playerId);
}

bool RegisterAvatarActor() {
    if (sCoopAvatarActorId >= 0) {
        return true;
    }
    if (ActorDB::Instance == nullptr) {
        return false;
    }

    ActorDBInit entry = {
        "Ocarina4Time_CoopAvatar",
        "Locally controlled cooperative player avatar",
        -1,
        ACTORCAT_NPC,
        ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED,
        OBJECT_GAMEPLAY_KEEP,
        sizeof(Player),
        (ActorFunc)CoopAvatarActor_Init,
        (ActorFunc)CoopAvatarActor_Destroy,
        (ActorFunc)CoopAvatarActor_Update,
        (ActorFunc)CoopAvatarActor_Draw,
        nullptr,
    };

    sCoopAvatarActorId = ActorDB::Instance->AddEntry(entry).entry.id;
    return sCoopAvatarActorId >= 0;
}

void ApplyAvatarAnimation(PlayState* play, Player* player, std::uint8_t playerId,
                           AvatarAnimationMode desiredMode) {
    if (play == nullptr || player == nullptr || playerId >= party::kMaxLocalPlayers ||
        sAvatarAnimationModes[playerId] == desiredMode) {
        return;
    }

    LinkAnimationHeader* animation = nullptr;
    switch (desiredMode) {
        case AvatarAnimationMode::Idle:
            animation = sAvatarIdleAnimations[playerId];
            break;
        case AvatarAnimationMode::Walk:
            switch (player->modelAnimType) {
                case PLAYER_ANIMTYPE_0:
                case PLAYER_ANIMTYPE_4:
                case PLAYER_ANIMTYPE_5:
                    animation = reinterpret_cast<LinkAnimationHeader*>(gPlayerAnim_link_normal_walk_free);
                    break;
                case PLAYER_ANIMTYPE_1:
                case PLAYER_ANIMTYPE_2:
                    animation = reinterpret_cast<LinkAnimationHeader*>(gPlayerAnim_link_normal_walk);
                    break;
                case PLAYER_ANIMTYPE_3:
                    animation = reinterpret_cast<LinkAnimationHeader*>(gPlayerAnim_link_fighter_walk_long);
                    break;
                default:
                    break;
            }
            break;
        case AvatarAnimationMode::Run:
            switch (player->modelAnimType) {
                case PLAYER_ANIMTYPE_0:
                case PLAYER_ANIMTYPE_4:
                case PLAYER_ANIMTYPE_5:
                    animation = reinterpret_cast<LinkAnimationHeader*>(gPlayerAnim_link_normal_run_free);
                    break;
                case PLAYER_ANIMTYPE_1:
                    animation = reinterpret_cast<LinkAnimationHeader*>(gPlayerAnim_link_fighter_run);
                    break;
                case PLAYER_ANIMTYPE_2:
                    animation = reinterpret_cast<LinkAnimationHeader*>(gPlayerAnim_link_normal_run);
                    break;
                case PLAYER_ANIMTYPE_3:
                    animation = reinterpret_cast<LinkAnimationHeader*>(gPlayerAnim_link_fighter_run_long);
                    break;
                default:
                    break;
            }
            break;
    }
    if (animation == nullptr) {
        return;
    }

    // A short negative morph blends from the current joint table, avoiding a
    // visible snap when a locally controlled avatar changes locomotion state.
    LinkAnimation_Change(play, &player->skelAnime, animation, 1.0F, 0.0F,
                         Animation_GetLastFrame(animation), ANIMMODE_LOOP, -4.0F);
    sAvatarAnimationModes[playerId] = desiredMode;
}

void CoopAvatarActor_Init(Actor* actor, PlayState* play) {
    Player* player = reinterpret_cast<Player*>(actor);
    const std::uint8_t playerId = GetPlayerId(actor);
    const party::PlayerContext* context =
        sPlayerContexts != nullptr ? sPlayerContexts->Get(playerId) : nullptr;
    const bool isRemote = context != nullptr && context->remote && context->hasRemoteVisual;
    const s32 originalAge = gSaveContext.linkAge;
    const u8 originalButtonItem0 = gSaveContext.equips.buttonItems[0];
    const s32 avatarAge = isRemote ? context->remoteVisual.linkAge : originalAge;
    gSaveContext.linkAge = avatarAge;
    if (isRemote) {
        gSaveContext.equips.buttonItems[0] = context->remoteVisual.buttonItem0;
    }

    actor->room = -1;
    player->itemAction = -1;
    player->heldItemAction = -1;
    player->heldItemId = ITEM_NONE;

    // Reuse the restricted model setup used by Anchor's DummyPlayer.
    // Never invoke Player_Init or Player_Update for this secondary actor.
    Player_UseItem(play, player, ITEM_NONE);
    Player_SetModelGroup(player, Player_ActionToModelGroup(player, player->heldItemAction));
    play->playerInit(player, play, gPlayerSkelHeaders[avatarAge]);
    gSaveContext.linkAge = originalAge;
    gSaveContext.equips.buttonItems[0] = originalButtonItem0;
    if (playerId < party::kMaxLocalPlayers) {
        sAvatarAge[playerId] = static_cast<std::int8_t>(avatarAge);
        sAvatarWasRemote[playerId] = isRemote;
        sAvatarIdleAnimations[playerId] =
            reinterpret_cast<LinkAnimationHeader*>(player->skelAnime.animation);
        sAvatarAnimationModes[playerId] = AvatarAnimationMode::Idle;
    }

    Effect_Delete(play, player->meleeWeaponEffectIndex);
    player->meleeWeaponEffectIndex = TOTAL_EFFECT_COUNT;
    play->func_11D54(player, play);

    actor->gravity = -1.0F;
    actor->minVelocityY = -20.0F;
    actor->speedXZ = 0.0F;
}

void CoopAvatarActor_Destroy(Actor* actor, PlayState* play) {
    (void)play;
    const std::uint8_t playerId = GetPlayerId(actor);
    if (playerId < party::kMaxLocalPlayers) {
        sInputReady[playerId] = false;
        sInputs[playerId] = {};
        sLastMotion[playerId] = party::PlayerMotion::Free;
        sAvatarAge[playerId] = -1;
        sAvatarWasRemote[playerId] = false;
        sAvatarIdleAnimations[playerId] = nullptr;
        sAvatarAnimationModes[playerId] = AvatarAnimationMode::Idle;
        sRemoteHasUpdate[playerId] = false;
        sRemoteLastUpdate[playerId] = {};
        // Actor_Delete frees this allocation immediately after the destroy callback.
        // Clear the registry token here so no context keeps a dangling actor pointer.
        if (sPlayerContexts != nullptr) {
            sPlayerContexts->UnbindActor(playerId);
        }
    }
}

void CoopAvatarActor_Update(Actor* actor, PlayState* play) {
    Player* player = reinterpret_cast<Player*>(actor);
    const std::uint8_t playerId = GetPlayerId(actor);
    if (playerId < kFirstSecondaryPlayer || playerId >= party::kMaxLocalPlayers) {
        Actor_Kill(actor);
        return;
    }
    // Actor_MoveXZGravity reads the original Link through GET_PLAYER(gPlayState).
    // Do not run a secondary actor update while the gameplay player is absent.
    if (play == nullptr || GET_PLAYER(play) == nullptr) {
        Actor_Kill(actor);
        if (sPlayerContexts != nullptr) {
            sPlayerContexts->UnbindActor(playerId);
        }
        return;
    }

    party::PlayerContext* context = sPlayerContexts != nullptr ? sPlayerContexts->Get(playerId) : nullptr;
    if (context == nullptr) {
        Actor_Kill(actor);
        return;
    }

    if (context->remote) {
        if (context->hasRemoteVisual) {
            const party::RemotePlayerVisualState& visual = context->remoteVisual;
            if (player->modelGroup != visual.modelGroup) {
                const s32 originalAge = gSaveContext.linkAge;
                const u8 originalButtonItem0 = gSaveContext.equips.buttonItems[0];
                gSaveContext.linkAge = visual.linkAge;
                gSaveContext.equips.buttonItems[0] = visual.buttonItem0;
                Player_SetModelGroup(player, visual.modelGroup);
                gSaveContext.linkAge = originalAge;
                gSaveContext.equips.buttonItems[0] = originalButtonItem0;
            }

            for (std::size_t i = 0; i < party::kRemoteSkeletonLimbCount; ++i) {
                sRemoteJointTables[playerId][i].x = visual.jointTable[i].x;
                sRemoteJointTables[playerId][i].y = visual.jointTable[i].y;
                sRemoteJointTables[playerId][i].z = visual.jointTable[i].z;
            }
            player->skelAnime.jointTable = sRemoteJointTables[playerId].data();
            player->skelAnime.movementFlags = visual.movementFlags;
            player->skelAnime.prevTransl.x = visual.previousTranslation.x;
            player->skelAnime.prevTransl.y = visual.previousTranslation.y;
            player->skelAnime.prevTransl.z = visual.previousTranslation.z;
            player->upperLimbRot.x = visual.upperLimbRotation.x;
            player->upperLimbRot.y = visual.upperLimbRotation.y;
            player->upperLimbRot.z = visual.upperLimbRotation.z;
            player->currentBoots = visual.currentBoots;
            player->currentShield = visual.currentShield;
            player->currentTunic = visual.currentTunic;
            player->heldItemId = visual.buttonItem0;
            player->itemAction = visual.itemAction;
            player->heldItemAction = visual.heldItemAction;
            player->unk_862 = visual.unknown862;
            player->unk_85C = visual.unknown85C;
        }

        const party::Vec3& target = context->player.position;
        const float dx = target.x - actor->world.pos.x;
        const float dy = target.y - actor->world.pos.y;
        const float dz = target.z - actor->world.pos.z;
        const float distanceSquared = dx * dx + dy * dy + dz * dz;
        const auto now = std::chrono::steady_clock::now();
        float elapsedSeconds = 1.0F / 60.0F;
        if (sRemoteHasUpdate[playerId]) {
            elapsedSeconds = std::chrono::duration<float>(now - sRemoteLastUpdate[playerId]).count();
        }
        sRemoteLastUpdate[playerId] = now;
        sRemoteHasUpdate[playerId] = true;

        if (!std::isfinite(distanceSquared) || distanceSquared > 40000.0F ||
            !std::isfinite(elapsedSeconds) || elapsedSeconds <= 0.0F || elapsedSeconds > 0.25F) {
            actor->world.pos.x = target.x;
            actor->world.pos.y = target.y;
            actor->world.pos.z = target.z;
        } else {
            // Exponential smoothing keeps remote movement responsive at both
            // low and high frame rates. A long pause snaps to the newest state.
            constexpr float kRemoteSmoothingRate = 25.0F;
            const float interpolation = 1.0F - std::exp(-kRemoteSmoothingRate * elapsedSeconds);
            actor->world.pos.x += dx * interpolation;
            actor->world.pos.y += dy * interpolation;
            actor->world.pos.z += dz * interpolation;
        }

        const float remoteYaw = std::atan2(context->player.facingX, context->player.facingZ);
        actor->shape.rot.y = static_cast<s16>(std::lround(remoteYaw * (32768.0F / kPi)));
        actor->world.rot.y = actor->shape.rot.y;
        actor->speedXZ = 0.0F;
        actor->velocity = {};
        actor->gravity = 0.0F;
        sLastMotion[playerId] = context->player.motion;
        Actor_SetFocus(actor, 50.0F);
        return;
    }

    if (context->player.motion == party::PlayerMotion::Carried && context->player.carriedBy.has_value()) {
        Actor* carrier = FindPlayerActor(play, *context->player.carriedBy);
        if (carrier == nullptr) {
            context->player.carriedBy.reset();
            context->player.motion = party::PlayerMotion::Free;
        } else {
            const float carrierYaw = static_cast<float>(carrier->shape.rot.y) * (kPi / 32768.0F);
            actor->world.pos.x = carrier->world.pos.x + std::sin(carrierYaw) * 24.0F;
            actor->world.pos.y = carrier->world.pos.y + 40.0F;
            actor->world.pos.z = carrier->world.pos.z + std::cos(carrierYaw) * 24.0F;
            actor->world.rot.y = carrier->shape.rot.y;
            actor->shape.rot.y = carrier->shape.rot.y;
            actor->speedXZ = 0.0F;
            actor->velocity = {};
            actor->gravity = 0.0F;
            actor->bgCheckFlags &= ~BGCHECKFLAG_GROUND;
            sLastMotion[playerId] = party::PlayerMotion::Carried;
            ApplyAvatarAnimation(play, player, playerId, AvatarAnimationMode::Idle);
            Actor_SetFocus(actor, 50.0F);
            LinkAnimation_Update(play, &player->skelAnime);
            return;
        }
    }

    if (context->player.motion == party::PlayerMotion::Airborne &&
        sLastMotion[playerId] != party::PlayerMotion::Airborne) {
        const float tossX = context->player.velocity.x / 60.0F;
        const float tossZ = context->player.velocity.z / 60.0F;
        actor->speedXZ = std::hypot(tossX, tossZ);
        actor->world.rot.y = static_cast<s16>(std::lround(std::atan2(tossX, tossZ) * (32768.0F / kPi)));
        actor->shape.rot.y = actor->world.rot.y;
        actor->velocity.y = context->player.velocity.y / 60.0F;
        actor->gravity = -1.0F;
        actor->bgCheckFlags &= ~BGCHECKFLAG_GROUND;
    } else if (sLastMotion[playerId] == party::PlayerMotion::Carried ||
               sLastMotion[playerId] == party::PlayerMotion::Airborne) {
        actor->gravity = -1.0F;
        actor->speedXZ = 0.0F;
        actor->velocity.y = 0.0F;
        actor->bgCheckFlags &= ~BGCHECKFLAG_GROUND;
    }

    if (context->player.motion == party::PlayerMotion::Airborne) {
        ApplyAvatarAnimation(play, player, playerId, AvatarAnimationMode::Idle);
        Actor_MoveXZGravity(actor);
        Actor_UpdateBgCheckInfo(play, actor, 26.0F, 6.0F, 100.0F, 7);
        if ((actor->bgCheckFlags & BGCHECKFLAG_GROUND) != 0 && actor->velocity.y <= 0.0F) {
            context->player.motion = party::PlayerMotion::Free;
            context->player.velocity = {};
            actor->speedXZ = 0.0F;
            actor->velocity.y = 0.0F;
        }
        sLastMotion[playerId] = context->player.motion;
        Actor_SetFocus(actor, 50.0F);
        LinkAnimation_Update(play, &player->skelAnime);
        return;
    }

    party::PlayerFrameInput input{};
    if (sInputReady[playerId]) {
        input = sInputs[playerId];
    }

    const auto command = party::BuildShipwrightMovementCommand(input, sCameraYaw[playerId]);
    actor->speedXZ = Approach(actor->speedXZ, command.speedXZ, kAccelerationPerFrame);

    if (command.hasDirection) {
        const float angle = command.yawRadians * (32768.0F / kPi);
        actor->world.rot.y = static_cast<s16>(std::lround(angle));
        actor->shape.rot.y = actor->world.rot.y;
    }

    const AvatarAnimationMode desiredAnimation =
        actor->speedXZ >= 3.25F ? AvatarAnimationMode::Run
        : actor->speedXZ >= 0.25F ? AvatarAnimationMode::Walk
                                  : AvatarAnimationMode::Idle;
    ApplyAvatarAnimation(play, player, playerId, desiredAnimation);

    // Shipwright owns gravity and scene collision.
    Actor_MoveXZGravity(actor);
    Actor_UpdateBgCheckInfo(play, actor, 26.0F, 6.0F, 100.0F, 7);
    sLastMotion[playerId] = party::PlayerMotion::Free;
    Actor_SetFocus(actor, 50.0F);
    // Advance the selected Link locomotion animation through the native
    // animation path without invoking the global Player_Update callback.
    LinkAnimation_Update(play, &player->skelAnime);
}

void CoopAvatarActor_Draw(Actor* actor, PlayState* play) {
    if (play == nullptr || GET_PLAYER(play) == nullptr) {
        return;
    }

    const std::uint8_t playerId = GetPlayerId(actor);
    const party::PlayerContext* context =
        sPlayerContexts != nullptr ? sPlayerContexts->Get(playerId) : nullptr;
    if (context != nullptr && context->remote && context->hasRemoteVisual) {
        const s32 originalAge = gSaveContext.linkAge;
        const u8 originalButtonItem0 = gSaveContext.equips.buttonItems[0];
        gSaveContext.linkAge = context->remoteVisual.linkAge;
        gSaveContext.equips.buttonItems[0] = context->remoteVisual.buttonItem0;
        Player_Draw(actor, play);
        gSaveContext.linkAge = originalAge;
        gSaveContext.equips.buttonItems[0] = originalButtonItem0;
        return;
    }
    Player_Draw(actor, play);
}

void SpawnAvatar(PlayState* play, Player* mainPlayer, std::uint8_t playerId) {
    const float mainYaw = static_cast<float>(mainPlayer->actor.shape.rot.y) * (kPi / 32768.0F);
    const float ringAngle =
        mainYaw + static_cast<float>(playerId - kFirstSecondaryPlayer) * (2.0F * kPi / 3.0F);
    const float x = mainPlayer->actor.world.pos.x + std::sin(ringAngle) * kSpawnRadius;
    const float y = mainPlayer->actor.world.pos.y;
    const float z = mainPlayer->actor.world.pos.z + std::cos(ringAngle) * kSpawnRadius;

    Actor_Spawn(&play->actorCtx, play, static_cast<s16>(sCoopAvatarActorId),
                x, y, z, 0, mainPlayer->actor.shape.rot.y, 0, static_cast<s16>(playerId));
}

void RestoreAppearanceDraw(PlayState* play) {
    if (!sAppearanceDrawActive) {
        return;
    }

    if (play != nullptr && play == sAppearanceDrawPlay) {
        for (std::uint8_t playerId = 0U; playerId < party::kMaxLocalPlayers; ++playerId) {
            Player* savedPlayer = sAppearanceDrawPlayers[playerId];
            if (savedPlayer == nullptr) {
                continue;
            }

            Actor* currentActor = FindPlayerActor(play, playerId);
            if (currentActor == reinterpret_cast<Actor*>(savedPlayer)) {
                savedPlayer->currentTunic = sAppearanceOriginalTunics[playerId];
            }
        }
    }

    sAppearanceDrawPlayers.fill(nullptr);
    sAppearanceOriginalTunics.fill(0);
    sAppearanceDrawActive = false;
    sAppearanceDrawPlay = nullptr;
}

void PublishActorState(party::PlayerContext& context, const Actor* actor) {
    const float yaw = static_cast<float>(actor->shape.rot.y) * (kPi / 32768.0F);
    context.actorToken = reinterpret_cast<std::uintptr_t>(actor);
    context.player.position = {actor->world.pos.x, actor->world.pos.y, actor->world.pos.z};
    context.player.velocity = {
        std::sin(yaw) * actor->speedXZ,
        actor->velocity.y,
        std::cos(yaw) * actor->speedXZ,
    };
    context.player.facingX = std::sin(yaw);
    context.player.facingZ = std::cos(yaw);
}

} // namespace

bool CoopAvatarActor_GetDrawInfo(PlayState* play, Player* player,
                                 std::uint8_t& playerSlot, bool& isRemote,
                                 std::int32_t& linkAge) {
    if (play == nullptr || player == nullptr) {
        return false;
    }

    if (player == GET_PLAYER(play)) {
        playerSlot = 0U;
        isRemote = false;
        linkAge = gSaveContext.linkAge;
        return true;
    }

    for (std::uint8_t candidateSlot = kFirstSecondaryPlayer;
         candidateSlot < party::kMaxLocalPlayers; ++candidateSlot) {
        Actor* avatar = FindAvatar(play, candidateSlot);
        if (avatar != &player->actor) {
            continue;
        }

        const party::PlayerContext* context =
            sPlayerContexts != nullptr ? sPlayerContexts->Get(candidateSlot) : nullptr;
        if (context == nullptr || sAvatarAge[candidateSlot] < 0) {
            return false;
        }

        playerSlot = candidateSlot;
        isRemote = context->remote;
        linkAge = context->remote && context->hasRemoteVisual
                      ? context->remoteVisual.linkAge
                      : sAvatarAge[candidateSlot];
        return true;
    }

    return false;
}

void CoopAvatarActor_BeginAppearanceDraw(
    PlayState* play, const std::array<std::int8_t, party::kMaxLocalPlayers>& tunicOverrides) {
    // Recover from a skipped/aborted draw before starting another scoped override.
    RestoreAppearanceDraw(play);
    if (play == nullptr || GET_PLAYER(play) == nullptr) {
        return;
    }

    for (std::uint8_t playerId = 0U; playerId < party::kMaxLocalPlayers; ++playerId) {
        const std::int8_t tunic = tunicOverrides[playerId];
        if (tunic < 0 || tunic > 2) {
            continue;
        }

        if (playerId != 0U) {
            const party::PlayerContext* context =
                sPlayerContexts != nullptr ? sPlayerContexts->Get(playerId) : nullptr;
            if (context == nullptr || context->remote) {
                continue;
            }
        }

        Actor* actor = FindPlayerActor(play, playerId);
        if (actor == nullptr) {
            continue;
        }

        Player* player = reinterpret_cast<Player*>(actor);
        sAppearanceDrawPlayers[playerId] = player;
        sAppearanceOriginalTunics[playerId] = player->currentTunic;
        player->currentTunic = static_cast<s8>(tunic);
        sAppearanceDrawActive = true;
    }

    if (sAppearanceDrawActive) {
        sAppearanceDrawPlay = play;
    }
}

void CoopAvatarActor_EndAppearanceDraw(PlayState* play) {
    RestoreAppearanceDraw(play);
}

void CoopAvatarActor_ResetAppearanceDraw() {
    // OnPlayDestroy runs while the old PlayState is being torn down. Drop raw
    // pointers without dereferencing actors from a scene that is about to die.
    sAppearanceDrawPlayers.fill(nullptr);
    sAppearanceOriginalTunics.fill(0);
    sAppearanceDrawActive = false;
    sAppearanceDrawPlay = nullptr;
}

void CoopAvatarActor_ResetMainPlayerInteraction(PlayState* play) {
    if (play != nullptr && GET_PLAYER(play) != nullptr &&
        sLastMotion[0] == party::PlayerMotion::Carried) {
        Actor* actor = &GET_PLAYER(play)->actor;
        if (sMainPlayerHasSavedGravity) {
            actor->gravity = sMainPlayerPreviousGravity;
        }
        actor->speedXZ = 0.0F;
        actor->velocity = {};
    }
    sMainPlayerHasSavedGravity = false;
    // Airborne throws are left to the native physics even if the session ends.
    sLastMotion[0] = party::PlayerMotion::Free;
}

void CoopAvatarActor_UpdateMainPlayerInteraction(PlayState* play, party::PartyRuntime& runtime) {
    if (play == nullptr || GET_PLAYER(play) == nullptr) {
        sLastMotion[0] = party::PlayerMotion::Free;
        return;
    }

    Player* player = GET_PLAYER(play);
    party::PlayerContext* context = runtime.GetContexts().Get(0U);
    if (context == nullptr || context->remote) {
        CoopAvatarActor_ResetMainPlayerInteraction(play);
        return;
    }

    Actor* actor = &player->actor;
    if (context->player.motion == party::PlayerMotion::Carried &&
        context->player.carriedBy.has_value()) {
        if (sLastMotion[0] != party::PlayerMotion::Carried) {
            sMainPlayerPreviousGravity = actor->gravity;
            sMainPlayerHasSavedGravity = true;
        }
        actor->world.pos.x = context->player.position.x;
        actor->world.pos.y = context->player.position.y;
        actor->world.pos.z = context->player.position.z;

        const float yaw = std::atan2(context->player.facingX, context->player.facingZ);
        const s16 facing = static_cast<s16>(std::lround(yaw * (32768.0F / kPi)));
        actor->world.rot.y = facing;
        actor->shape.rot.y = facing;
        actor->speedXZ = 0.0F;
        actor->velocity = {};
        actor->gravity = 0.0F;
        actor->bgCheckFlags &= ~BGCHECKFLAG_GROUND;
        sLastMotion[0] = party::PlayerMotion::Carried;
        return;
    }

    if (context->player.motion == party::PlayerMotion::Airborne) {
        if (sLastMotion[0] == party::PlayerMotion::Carried && sMainPlayerHasSavedGravity) {
            actor->gravity = sMainPlayerPreviousGravity;
            sMainPlayerHasSavedGravity = false;
        }
        if (sLastMotion[0] != party::PlayerMotion::Airborne) {
            const float horizontalX = context->player.velocity.x / 60.0F;
            const float horizontalZ = context->player.velocity.z / 60.0F;
            actor->speedXZ = std::hypot(horizontalX, horizontalZ);
            if (actor->speedXZ > 0.0001F) {
                const s16 facing = static_cast<s16>(
                    std::lround(std::atan2(horizontalX, horizontalZ) * (32768.0F / kPi)));
                actor->world.rot.y = facing;
                actor->shape.rot.y = facing;
            }
            actor->velocity.y = context->player.velocity.y / 60.0F;
            actor->gravity = -1.0F;
            actor->bgCheckFlags &= ~BGCHECKFLAG_GROUND;
        }

        if ((actor->bgCheckFlags & BGCHECKFLAG_GROUND) != 0 && actor->velocity.y <= 0.0F) {
            context->player.motion = party::PlayerMotion::Free;
            context->player.velocity = {};
            actor->speedXZ = 0.0F;
            actor->velocity.y = 0.0F;
            sLastMotion[0] = party::PlayerMotion::Free;
            return;
        }

        sLastMotion[0] = party::PlayerMotion::Airborne;
        return;
    }

    if (sLastMotion[0] == party::PlayerMotion::Carried) {
        // Restore the exact gravity value that the engine was using before
        // the passenger state temporarily suspended native movement.
        if (sMainPlayerHasSavedGravity) {
            actor->gravity = sMainPlayerPreviousGravity;
        }
        sMainPlayerHasSavedGravity = false;
        actor->speedXZ = 0.0F;
        actor->velocity = {};
    }
    sLastMotion[0] = party::PlayerMotion::Free;
}

void CoopAvatarActor_Sync(PlayState* play, party::PartyRuntime& runtime) {
    if (play == nullptr) {
        return;
    }

    Player* mainPlayer = GET_PLAYER(play);
    auto& contexts = runtime.GetContexts();
    sPlayerContexts = &contexts;

    // Publish the real Link too, so group-camera logic has a live position for slot 0.
    if (mainPlayer != nullptr) {
        if (party::PlayerContext* mainContext = contexts.Get(0U)) {
            PublishActorState(*mainContext, &mainPlayer->actor);
            contexts.BindActor(0U, reinterpret_cast<std::uintptr_t>(&mainPlayer->actor));
        }
    }

    for (std::uint8_t playerId = kFirstSecondaryPlayer;
         playerId < party::kMaxLocalPlayers; ++playerId) {
        party::PlayerContext* context = contexts.Get(playerId);
        Actor* actor = FindAvatar(play, playerId);

        if (context == nullptr || mainPlayer == nullptr) {
            sInputReady[playerId] = false;
            sInputs[playerId] = {};
            if (context != nullptr) {
                contexts.UnbindActor(playerId);
            }
            if (actor != nullptr && actor->update != nullptr) {
                Actor_Kill(actor);
            }
            continue;
        }

        if (!RegisterAvatarActor()) {
            sInputReady[playerId] = false;
            contexts.UnbindActor(playerId);
            continue;
        }

        if (actor == nullptr) {
            SpawnAvatar(play, mainPlayer, playerId);
            actor = FindAvatar(play, playerId);
        }

        if (actor == nullptr || actor->update == nullptr) {
            sInputReady[playerId] = false;
            contexts.UnbindActor(playerId);
            continue;
        }

        const std::int8_t desiredAge =
            context->remote && context->hasRemoteVisual
                ? static_cast<std::int8_t>(context->remoteVisual.linkAge)
                : static_cast<std::int8_t>(gSaveContext.linkAge);
        if (sAvatarWasRemote[playerId] != context->remote ||
            (sAvatarAge[playerId] >= 0 && sAvatarAge[playerId] != desiredAge)) {
            sInputReady[playerId] = false;
            contexts.UnbindActor(playerId);
            Actor_Kill(actor);
            continue;
        }

        if (context->remote) {
            const auto currentScene = static_cast<std::uint16_t>(play->sceneNum);
            const auto currentRoom = static_cast<std::int16_t>(play->roomCtx.curRoom.num);
            if (context->remoteSceneId != currentScene || context->remoteRoomId != currentRoom) {
                sInputReady[playerId] = false;
                contexts.UnbindActor(playerId);
                if (actor->update != nullptr) {
                    Actor_Kill(actor);
                }
                continue;
            }

            sInputReady[playerId] = false;
            sInputs[playerId] = {};
            sCameraYaw[playerId] = context->camera.yaw;
            contexts.BindActor(playerId, reinterpret_cast<std::uintptr_t>(actor));
            continue;
        }

        sInputs[playerId] = context->input;
        sCameraYaw[playerId] = context->camera.yaw;
        sInputReady[playerId] = true;

        // Preserve the runtime's carry/toss state until the actor update applies it.
        // Once an airborne throw is being simulated, publish engine motion normally.
        if (context->player.motion == party::PlayerMotion::Free ||
            (context->player.motion == party::PlayerMotion::Airborne &&
             sLastMotion[playerId] == party::PlayerMotion::Airborne)) {
            PublishActorState(*context, actor);
        }
        contexts.BindActor(playerId, reinterpret_cast<std::uintptr_t>(actor));
    }
}

} // namespace Ocarina4Time
