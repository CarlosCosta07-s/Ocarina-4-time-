#include "CharacterModelRenderer.hpp"

#include "CoopAvatarActor.hpp"

#include "party/CharacterCustomizationPersistence.hpp"

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ResourceManagerHelpers.h"
#include "soh/ShipInit.hpp"

#include <ship/Context.h>

#include <libultraship/bridge/consolevariablebridge.h>

extern "C" {
#include "z64.h"
#include "macros.h"
#include "functions.h"
#include "variables.h"
extern SaveContext gSaveContext;
}

#include <array>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace Ocarina4Time {
namespace {

#define CVAR_PARTY_PARTS_ENABLED CVAR_ENHANCEMENT("Ocarina4TimePartsEnabled")

constexpr std::size_t kPlayerAppearanceSlots = 4U;
constexpr std::size_t kMaximumFragmentsPerLinkLimb = 64U;
constexpr float kPi = 3.14159265358979323846F;
constexpr float kRadiansToBinaryAngle = 32768.0F / kPi;

party::CharacterPartCatalog sCharacterPartCatalog{};
std::array<party::CharacterAppearance, kPlayerAppearanceSlots> sAppearances{};
std::array<party::CharacterAssembly, kPlayerAppearanceSlots> sAssemblies{};
std::array<party::CharacterAge, kPlayerAppearanceSlots> sAges{};
std::array<bool, kPlayerAppearanceSlots> sAppearanceValid{};

s16 RadiansToBinaryAngle(float radians) {
    const float wrapped = std::remainder(radians, 2.0F * kPi);
    return static_cast<s16>(std::lround(wrapped * kRadiansToBinaryAngle));
}

s32 GetPlayerLimbIndex(party::CharacterAttachmentPoint attachment) {
    switch (attachment) {
        case party::CharacterAttachmentPoint::Head:
            return PLAYER_LIMB_HEAD;
        case party::CharacterAttachmentPoint::Hat:
            return PLAYER_LIMB_HAT;
        case party::CharacterAttachmentPoint::UpperTorso:
            return PLAYER_LIMB_UPPER;
        case party::CharacterAttachmentPoint::Waist:
            return PLAYER_LIMB_WAIST;
        case party::CharacterAttachmentPoint::LeftShoulder:
            return PLAYER_LIMB_L_SHOULDER;
        case party::CharacterAttachmentPoint::LeftForearm:
            return PLAYER_LIMB_L_FOREARM;
        case party::CharacterAttachmentPoint::LeftHand:
            return PLAYER_LIMB_L_HAND;
        case party::CharacterAttachmentPoint::RightShoulder:
            return PLAYER_LIMB_R_SHOULDER;
        case party::CharacterAttachmentPoint::RightForearm:
            return PLAYER_LIMB_R_FOREARM;
        case party::CharacterAttachmentPoint::RightHand:
            return PLAYER_LIMB_R_HAND;
        case party::CharacterAttachmentPoint::LeftThigh:
            return PLAYER_LIMB_L_THIGH;
        case party::CharacterAttachmentPoint::LeftShin:
            return PLAYER_LIMB_L_SHIN;
        case party::CharacterAttachmentPoint::LeftFoot:
            return PLAYER_LIMB_L_FOOT;
        case party::CharacterAttachmentPoint::RightThigh:
            return PLAYER_LIMB_R_THIGH;
        case party::CharacterAttachmentPoint::RightShin:
            return PLAYER_LIMB_R_SHIN;
        case party::CharacterAttachmentPoint::RightFoot:
            return PLAYER_LIMB_R_FOOT;
        case party::CharacterAttachmentPoint::Back:
            return PLAYER_LIMB_SHEATH;
        case party::CharacterAttachmentPoint::Front:
            return PLAYER_LIMB_TORSO;
        case party::CharacterAttachmentPoint::Count:
        default:
            return -1;
    }
}

bool BuildCharacterLimbDisplayList(PlayState* play,
                                   std::uint8_t playerSlot,
                                   s32 limbIndex,
                                   Gfx* originalDisplayList,
                                   Gfx** outputDisplayList) {
    if (play == nullptr || playerSlot >= kPlayerAppearanceSlots ||
        outputDisplayList == nullptr || !sAppearanceValid[playerSlot]) {
        return false;
    }

    const party::CharacterAssembly& assembly = sAssemblies[playerSlot];
    std::array<Gfx*, kMaximumFragmentsPerLinkLimb> donorDisplayLists{};
    std::array<Mtx*, kMaximumFragmentsPerLinkLimb> donorTransforms{};
    std::size_t selectedCount = 0U;
    bool replaceOriginal = false;

    for (const party::ResolvedCharacterMesh& mesh : assembly.meshes) {
        if (GetPlayerLimbIndex(mesh.targetAttachment) != limbIndex ||
            selectedCount >= donorDisplayLists.size()) {
            continue;
        }

        Gfx* donor = ResourceMgr_LoadGfxByName(mesh.sourceDisplayListPath.c_str());
        if (donor == nullptr) {
            continue;
        }

        auto* transform = static_cast<Mtx*>(Graph_Alloc(play->state.gfxCtx, sizeof(Mtx)));
        if (transform == nullptr) {
            continue;
        }

        Matrix_Push();
        Matrix_Translate(mesh.fit.translation.x,
                         mesh.fit.translation.y,
                         mesh.fit.translation.z,
                         MTXMODE_NEW);
        Matrix_RotateZYX(RadiansToBinaryAngle(mesh.fit.rotationRadians.x),
                         RadiansToBinaryAngle(mesh.fit.rotationRadians.y),
                         RadiansToBinaryAngle(mesh.fit.rotationRadians.z),
                         MTXMODE_APPLY);
        Matrix_Scale(mesh.fit.scale.x, mesh.fit.scale.y, mesh.fit.scale.z, MTXMODE_APPLY);
        MATRIX_TOMTX(transform);
        Matrix_Pop();

        donorDisplayLists[selectedCount] = donor;
        donorTransforms[selectedCount] = transform;
        replaceOriginal = replaceOriginal || mesh.replaceTargetLimb;
        ++selectedCount;
    }

    if (selectedCount == 0U) {
        return false;
    }

    // Do not suppress the vanilla limb until every donor transform needed for
    // this frame has a valid allocation.
    const bool drawOriginal = originalDisplayList != nullptr && !replaceOriginal;
    const std::size_t commandCount = (drawOriginal ? 1U : 0U) + (selectedCount * 3U) + 1U;
    auto* wrapper = static_cast<Gfx*>(Graph_Alloc(
        play->state.gfxCtx, commandCount * sizeof(Gfx)));
    if (wrapper == nullptr) {
        return false;
    }

    Gfx* cursor = wrapper;
    if (drawOriginal) {
        gSPDisplayList(cursor++, originalDisplayList);
    }

    for (std::size_t index = 0U; index < selectedCount; ++index) {
        // The limb's native joint matrix is already active when this wrapper
        // executes. Push+multiply applies the donor fit in that local space.
        gSPMatrix(cursor++, donorTransforms[index], G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
        gSPDisplayList(cursor++, donorDisplayLists[index]);
        gSPPopMatrix(cursor++, G_MTX_MODELVIEW);
    }

    gSPEndDisplayList(cursor);
    *outputDisplayList = wrapper;
    return true;
}


std::filesystem::path GetCharacterCustomizationSavePath() {
    Ship::Context* context = Ship::Context::GetRawInstance();
    if (context == nullptr) {
        return {};
    }
    return std::filesystem::path(context->GetAppDirectoryPath()) /
           "Ocarina4Time" / "character_customization.o4t";
}

bool LoadCharacterModelCustomizationsFromDisk() {
    const std::filesystem::path path = GetCharacterCustomizationSavePath();
    if (path.empty()) {
        return false;
    }

    const auto readSave = [](const std::filesystem::path& candidatePath,
                             std::string& serialized) {
        std::error_code error;
        const std::uintmax_t fileSize = std::filesystem::file_size(candidatePath, error);
        if (error || fileSize == 0U ||
            fileSize > party::kMaximumCharacterCustomizationFileBytes) {
            return false;
        }

        std::ifstream file(candidatePath, std::ios::binary);
        if (!file) {
            return false;
        }
        std::string candidate(static_cast<std::size_t>(fileSize), '\0');
        file.read(candidate.data(), static_cast<std::streamsize>(candidate.size()));
        if (!file) {
            return false;
        }
        serialized = std::move(candidate);
        return true;
    };

    std::string serialized;
    bool readSuccessfully = readSave(path, serialized);
    if (!readSuccessfully) {
        std::filesystem::path backupPath = path;
        backupPath += ".bak";
        readSuccessfully = readSave(backupPath, serialized);
    }
    if (!readSuccessfully) {
        return false;
    }

    party::CharacterCustomizationSaveData saveData{};
    if (!party::DeserializeCharacterCustomizationSaveData(serialized, saveData)) {
        std::filesystem::path backupPath = path;
        backupPath += ".bak";
        if (!readSave(backupPath, serialized) ||
            !party::DeserializeCharacterCustomizationSaveData(serialized, saveData)) {
            return false;
        }
    }

    party::CharacterPartCatalog loadedCatalog;
    for (party::CharacterPartDefinition& definition : saveData.parts) {
        if (!loadedCatalog.RegisterPart(std::move(definition))) {
            return false;
        }
    }

    std::array<party::CharacterAssembly, kPlayerAppearanceSlots> loadedAssemblies{};
    for (std::size_t playerSlot = 0U; playerSlot < kPlayerAppearanceSlots; ++playerSlot) {
        if (!party::BuildCharacterAssembly(saveData.appearances[playerSlot],
                                           saveData.ages[playerSlot],
                                           loadedCatalog,
                                           loadedAssemblies[playerSlot])) {
            return false;
        }
    }

    sCharacterPartCatalog = std::move(loadedCatalog);
    sAppearances = saveData.appearances;
    sAges = saveData.ages;
    sAssemblies = std::move(loadedAssemblies);
    sAppearanceValid.fill(true);
    return true;
}

void RegisterCharacterModelRenderer() {
    static_cast<void>(LoadCharacterModelCustomizationsFromDisk());

    REGISTER_VB_SHOULD(VB_PLAYER_OVERRIDE_LIMB_DRAW, {
        if (CVarGetInteger(CVAR_PARTY_PARTS_ENABLED, 0) == 0) {
            return;
        }

        const s32 limbIndex = va_arg(args, s32);
        Gfx** displayList = va_arg(args, Gfx**);
        Player* player = static_cast<Player*>(va_arg(args, void*));
        PlayState* play = va_arg(args, PlayState*);

        if (player == nullptr || play == nullptr || displayList == nullptr) {
            return;
        }

        std::uint8_t playerSlot = 0U;
        bool isRemote = false;
        std::int32_t linkAge = LINK_AGE_CHILD;
        if (!CoopAvatarActor_GetDrawInfo(play, player, playerSlot, isRemote, linkAge) ||
            isRemote || playerSlot >= kPlayerAppearanceSlots || !sAppearanceValid[playerSlot]) {
            return;
        }

        const party::CharacterAge liveAge =
            linkAge == LINK_AGE_ADULT ? party::CharacterAge::Adult : party::CharacterAge::Child;
        if (sAges[playerSlot] != liveAge) {
            return;
        }

        Gfx* replacement = nullptr;
        if (BuildCharacterLimbDisplayList(play, playerSlot, limbIndex, *displayList, &replacement)) {
            *displayList = replacement;
        }
    });
}

static RegisterShipInitFunc sCharacterModelRendererInit(RegisterCharacterModelRenderer);

} // namespace

bool RegisterCharacterPartDefinition(party::CharacterPartDefinition definition) {
    if (!sCharacterPartCatalog.RegisterPart(std::move(definition))) {
        return false;
    }

    for (std::size_t playerSlot = 0U; playerSlot < kPlayerAppearanceSlots; ++playerSlot) {
        if (!sAppearanceValid[playerSlot]) {
            continue;
        }

        party::CharacterAssembly updatedAssembly{};
        if (party::BuildCharacterAssembly(sAppearances[playerSlot], sAges[playerSlot],
                                          sCharacterPartCatalog, updatedAssembly)) {
            sAssemblies[playerSlot] = std::move(updatedAssembly);
        } else {
            sAppearanceValid[playerSlot] = false;
            sAssemblies[playerSlot].meshes.clear();
        }
    }

    return true;
}

bool SetPlayerCharacterAppearance(std::uint8_t playerSlot,
                                  const party::CharacterAppearance& appearance,
                                  party::CharacterAge age) {
    if (playerSlot >= kPlayerAppearanceSlots) {
        return false;
    }

    party::CharacterAssembly candidate{};
    if (!party::BuildCharacterAssembly(appearance, age, sCharacterPartCatalog, candidate)) {
        return false;
    }

    sAppearances[playerSlot] = appearance;
    sAges[playerSlot] = age;
    sAssemblies[playerSlot] = std::move(candidate);
    sAppearanceValid[playerSlot] = true;
    return true;
}

bool GetPlayerCharacterAppearance(std::uint8_t playerSlot,
                                  party::CharacterAppearance& appearance,
                                  party::CharacterAge& age) {
    if (playerSlot >= kPlayerAppearanceSlots || !sAppearanceValid[playerSlot]) {
        return false;
    }

    appearance = sAppearances[playerSlot];
    age = sAges[playerSlot];
    return true;
}

std::vector<CharacterPartMenuOption> GetCharacterPartOptions(party::CharacterPartSlot slot,
                                                              party::CharacterAge age) {
    std::vector<CharacterPartMenuOption> options;
    if (slot >= party::CharacterPartSlot::Count) {
        return options;
    }

    const std::uint8_t requiredAgeMask =
        age == party::CharacterAge::Adult ? party::kCharacterSupportsAdult
                                          : party::kCharacterSupportsChild;
    const auto matchingParts = sCharacterPartCatalog.GetPartsForSlot(slot);
    options.reserve(matchingParts.size());
    for (const party::CharacterPartDefinition* definition : matchingParts) {
        if (definition == nullptr ||
            (definition->supportedAgeMask & requiredAgeMask) == 0U) {
            continue;
        }
        options.push_back({definition->id, definition->displayName});
    }
    // CharacterPartCatalog is ID ordered; preserve that order for stable menu navigation.
    return options;
}


bool SaveCharacterModelCustomizations() {
    const std::filesystem::path path = GetCharacterCustomizationSavePath();
    if (path.empty()) {
        return false;
    }

    party::CharacterCustomizationSaveData saveData{};
    saveData.parts = sCharacterPartCatalog.GetAllParts();
    for (std::size_t playerSlot = 0U; playerSlot < kPlayerAppearanceSlots; ++playerSlot) {
        if (sAppearanceValid[playerSlot]) {
            saveData.appearances[playerSlot] = sAppearances[playerSlot];
            saveData.ages[playerSlot] = sAges[playerSlot];
        } else {
            saveData.appearances[playerSlot] = {};
            saveData.ages[playerSlot] = party::CharacterAge::Child;
        }
    }

    std::string serialized;
    if (!party::SerializeCharacterCustomizationSaveData(saveData, serialized)) {
        return false;
    }

    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error) {
        return false;
    }

    std::filesystem::path temporaryPath = path;
    temporaryPath += ".tmp";
    {
        std::ofstream file(temporaryPath, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
        file.close();
        if (!file) {
            std::filesystem::remove(temporaryPath, error);
            return false;
        }
    }

    std::filesystem::rename(temporaryPath, path, error);
    if (error) {
        // Windows rename does not replace an existing destination. Move the
        // previous file aside and restore it if publishing the new file fails.
        error.clear();
        std::filesystem::path backupPath = path;
        backupPath += ".bak";
        const bool hadPreviousFile = std::filesystem::exists(path, error);
        if (error) {
            std::error_code cleanupError;
            std::filesystem::remove(temporaryPath, cleanupError);
            return false;
        }

        if (hadPreviousFile) {
            std::filesystem::remove(backupPath, error);
            if (error) {
                std::error_code cleanupError;
                std::filesystem::remove(temporaryPath, cleanupError);
                return false;
            }
            error.clear();
            std::filesystem::rename(path, backupPath, error);
            if (error) {
                std::error_code cleanupError;
                std::filesystem::remove(temporaryPath, cleanupError);
                return false;
            }
        }

        error.clear();
        std::filesystem::rename(temporaryPath, path, error);
        if (error) {
            if (hadPreviousFile) {
                error.clear();
                std::filesystem::rename(backupPath, path, error);
            }
            std::error_code cleanupError;
            std::filesystem::remove(temporaryPath, cleanupError);
            return false;
        }

        if (hadPreviousFile) {
            std::error_code cleanupError;
            std::filesystem::remove(backupPath, cleanupError);
        }
        return true;
    }
    return true;
}

void ClearCharacterModelCustomizations() {
    sCharacterPartCatalog.Clear();
    for (std::size_t playerSlot = 0U; playerSlot < kPlayerAppearanceSlots; ++playerSlot) {
        sAppearances[playerSlot] = {};
        sAssemblies[playerSlot].meshes.clear();
        sAppearanceValid[playerSlot] = false;
    }
}

} // namespace Ocarina4Time
