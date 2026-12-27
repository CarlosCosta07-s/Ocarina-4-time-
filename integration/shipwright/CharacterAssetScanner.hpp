#pragma once

#include "party/CharacterMeshBounds.hpp"
#include "party/CharacterCustomization.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Ocarina4Time {

enum class CharacterAssetSkeletonKind : std::uint8_t {
    Normal,
    Flex,
    Curve,
    Unknown,
};

enum class CharacterAssetLimbKind : std::uint8_t {
    Standard,
    Lod,
    Skin,
    Curve,
    Unsupported,
};

struct CharacterAssetLimb {
    std::uint16_t hookLimbIndex = 0U;
    std::string resourcePath{};
    std::string primaryDisplayListPath{};
    std::string secondaryDisplayListPath{};
    CharacterAssetLimbKind kind = CharacterAssetLimbKind::Unsupported;
    bool hasDisplayList = false;
    bool requiresSkinning = false;
    bool requiresSpecializedRenderer = false;
    std::int16_t jointX = 0;
    std::int16_t jointY = 0;
    std::int16_t jointZ = 0;
    party::CharacterMeshBounds vertexBounds{};
    bool vertexBoundsComplete = false;
};

struct CharacterAssetStaticMesh {
    std::string resourcePath{};
    std::string displayName{};
    std::string objectFolder{};
    std::size_t instructionCount = 0U;
    bool isCustomAsset = false;
    bool referencedBySkeleton = false;
    party::CharacterMeshBounds vertexBounds{};
    bool vertexBoundsComplete = false;
};

struct CharacterAssetSkeleton {
    std::string resourcePath{};
    std::string displayName{};
    CharacterAssetSkeletonKind skeletonKind = CharacterAssetSkeletonKind::Unknown;
    std::uint16_t limbCount = 0U;
    std::uint16_t drawableLimbCount = 0U;
    std::uint16_t skinnedLimbCount = 0U;
    std::uint16_t specializedLimbCount = 0U;
    std::vector<CharacterAssetLimb> limbs{};
};

struct CharacterAssetScanResult {
    bool scanned = false;
    bool truncated = false;
    bool boundsBudgetExhausted = false;
    std::size_t examinedResourceCount = 0U;
    std::size_t rejectedSkeletonCount = 0U;
    std::vector<CharacterAssetSkeleton> skeletons{};
    std::vector<CharacterAssetStaticMesh> staticMeshes{};
    std::string statusMessage{};
};

// The scan is intentionally user-triggered because reading the archive index
// and opening skeleton resources can be expensive on slower devices.
void ScanCharacterAssetLibrary();
const CharacterAssetScanResult& GetCharacterAssetScanResult();

// Creates one calibrated catalogue entry from a rigid, completely measured limb.
// The target bounds and anchors are explicit: the scanner never guesses which
// source limb corresponds to a Link body slot.
bool AppendCharacterAssetLimbToPart(
    const CharacterAssetSkeleton& skeleton,
    const CharacterAssetLimb& sourceLimb,
    party::CharacterAttachmentPoint targetAttachment,
    const party::CharacterBounds& targetBounds,
    const party::Vec3& sourceAnchor,
    const party::Vec3& targetAnchor,
    const party::Vec3& rotationOffsetRadians,
    party::CharacterPartDefinition& definition);

bool BuildCharacterPartDefinitionFromLimb(
    const CharacterAssetSkeleton& skeleton,
    const CharacterAssetLimb& sourceLimb,
    std::uint16_t partId,
    party::CharacterPartSlot slot,
    const std::string& displayName,
    party::CharacterAttachmentPoint targetAttachment,
    const party::CharacterBounds& targetBounds,
    const party::Vec3& sourceAnchor,
    const party::Vec3& targetAnchor,
    const party::Vec3& rotationOffsetRadians,
    std::uint8_t supportedAgeMask,
    party::CharacterPartDefinition& output);

const char* GetCharacterAssetSkeletonKindName(CharacterAssetSkeletonKind kind);
const char* GetCharacterAssetLimbKindName(CharacterAssetLimbKind kind);

} // namespace Ocarina4Time
