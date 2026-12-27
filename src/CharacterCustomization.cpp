#include "party/CharacterCustomization.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace party {
namespace {

constexpr float kMinimumExtent = 0.0001F;
constexpr float kMinimumFitScale = 0.05F;
constexpr float kMaximumFitScale = 8.0F;

bool IsFinite(float value) {
    return std::isfinite(value);
}

bool IsFiniteVec3(const Vec3& value) {
    return IsFinite(value.x) && IsFinite(value.y) && IsFinite(value.z);
}

bool IsValidSlot(CharacterPartSlot slot) {
    return static_cast<std::size_t>(slot) < kCharacterPartSlotCount;
}

bool IsValidAttachment(CharacterAttachmentPoint point) {
    return static_cast<std::uint8_t>(point) <
           static_cast<std::uint8_t>(CharacterAttachmentPoint::Count);
}

bool IsValidBounds(const CharacterBounds& bounds, Vec3& extent) {
    if (!IsFiniteVec3(bounds.minimum) || !IsFiniteVec3(bounds.maximum)) {
        return false;
    }

    extent = {
        bounds.maximum.x - bounds.minimum.x,
        bounds.maximum.y - bounds.minimum.y,
        bounds.maximum.z - bounds.minimum.z,
    };
    return IsFiniteVec3(extent) && extent.x > kMinimumExtent &&
           extent.y > kMinimumExtent && extent.z > kMinimumExtent;
}

Vec3 RotateEulerXYZ(const Vec3& value, const Vec3& rotation) {
    // The runtime transform applies X, then Y, then Z rotation. The same order
    // is used for bounds and anchors so their final positions remain coherent.
    const float cosX = std::cos(rotation.x);
    const float sinX = std::sin(rotation.x);
    const float cosY = std::cos(rotation.y);
    const float sinY = std::sin(rotation.y);
    const float cosZ = std::cos(rotation.z);
    const float sinZ = std::sin(rotation.z);

    const float afterXy = value.y * cosX - value.z * sinX;
    const float afterXz = value.y * sinX + value.z * cosX;
    const float afterYx = value.x * cosY + afterXz * sinY;
    const float afterYz = -value.x * sinY + afterXz * cosY;

    return {
        afterYx * cosZ - afterXy * sinZ,
        afterYx * sinZ + afterXy * cosZ,
        afterYz,
    };
}

bool GetMaximumContainedScale(const CharacterBounds& sourceBounds,
                                const CharacterBounds& targetBounds,
                                const Vec3& sourceAnchor,
                                const Vec3& targetAnchor,
                                const Vec3& rotation,
                                float& maximumScale) {
    const bool targetAnchorInside =
        targetAnchor.x >= targetBounds.minimum.x && targetAnchor.x <= targetBounds.maximum.x &&
        targetAnchor.y >= targetBounds.minimum.y && targetAnchor.y <= targetBounds.maximum.y &&
        targetAnchor.z >= targetBounds.minimum.z && targetAnchor.z <= targetBounds.maximum.z;
    if (!targetAnchorInside) {
        return false;
    }

    float allowedScale = std::numeric_limits<float>::max();
    for (unsigned int corner = 0U; corner < 8U; ++corner) {
        const Vec3 sourceCorner{
            (corner & 1U) != 0U ? sourceBounds.maximum.x : sourceBounds.minimum.x,
            (corner & 2U) != 0U ? sourceBounds.maximum.y : sourceBounds.minimum.y,
            (corner & 4U) != 0U ? sourceBounds.maximum.z : sourceBounds.minimum.z,
        };
        const Vec3 sourceOffset{
            sourceCorner.x - sourceAnchor.x,
            sourceCorner.y - sourceAnchor.y,
            sourceCorner.z - sourceAnchor.z,
        };
        const Vec3 rotatedOffset = RotateEulerXYZ(sourceOffset, rotation);
        if (!IsFiniteVec3(rotatedOffset)) {
            return false;
        }

        const float values[] = {rotatedOffset.x, rotatedOffset.y, rotatedOffset.z};
        const float minimumMargins[] = {
            targetAnchor.x - targetBounds.minimum.x,
            targetAnchor.y - targetBounds.minimum.y,
            targetAnchor.z - targetBounds.minimum.z,
        };
        const float maximumMargins[] = {
            targetBounds.maximum.x - targetAnchor.x,
            targetBounds.maximum.y - targetAnchor.y,
            targetBounds.maximum.z - targetAnchor.z,
        };

        for (std::size_t axis = 0U; axis < 3U; ++axis) {
            if (values[axis] > kMinimumExtent) {
                allowedScale = std::min(allowedScale, maximumMargins[axis] / values[axis]);
            } else if (values[axis] < -kMinimumExtent) {
                allowedScale = std::min(allowedScale, minimumMargins[axis] / -values[axis]);
            }
        }
    }

    if (!IsFinite(allowedScale) || allowedScale <= 0.0F) {
        return false;
    }
    maximumScale = allowedScale;
    return true;
}

std::uint8_t GetAgeMask(CharacterAge age) {
    switch (age) {
        case CharacterAge::Child:
            return kCharacterSupportsChild;
        case CharacterAge::Adult:
            return kCharacterSupportsAdult;
    }
    return 0U;
}

bool IsValidDefinition(const CharacterPartDefinition& definition) {
    if (definition.id == kNoCharacterPart || !IsValidSlot(definition.slot) ||
        definition.displayName.empty() || definition.meshes.empty() ||
        definition.supportedAgeMask == 0U ||
        (definition.supportedAgeMask &
         static_cast<std::uint8_t>(~(kCharacterSupportsChild | kCharacterSupportsAdult))) != 0U) {
        return false;
    }

    for (const CharacterPartMeshFragment& fragment : definition.meshes) {
        CharacterFitTransform fit{};
        const std::string& modelName = fragment.sourceModelName.empty()
                                           ? definition.sourceModelName
                                           : fragment.sourceModelName;
        const std::string& skeletonPath = fragment.sourceSkeletonPath.empty()
                                              ? definition.sourceSkeletonPath
                                              : fragment.sourceSkeletonPath;
        if (fragment.sourceLimbIndex == 0U || modelName.empty() || skeletonPath.empty() ||
            !IsValidAttachment(fragment.targetAttachment) ||
            fragment.sourceDisplayListPath.empty() ||
            !ComputeCharacterFitTransform(fragment, fit)) {
            return false;
        }
    }
    return true;
}

} // namespace

bool CharacterPartCatalog::RegisterPart(CharacterPartDefinition definition) {
    if (!IsValidDefinition(definition) || mParts.find(definition.id) != mParts.end()) {
        return false;
    }
    mParts.emplace(definition.id, std::move(definition));
    return true;
}

const CharacterPartDefinition* CharacterPartCatalog::FindPart(std::uint16_t id) const {
    const auto part = mParts.find(id);
    return part == mParts.end() ? nullptr : &part->second;
}

std::vector<const CharacterPartDefinition*> CharacterPartCatalog::GetPartsForSlot(
    CharacterPartSlot slot) const {
    std::vector<const CharacterPartDefinition*> result;
    if (!IsValidSlot(slot)) {
        return result;
    }

    for (const auto& entry : mParts) {
        if (entry.second.slot == slot) {
            result.push_back(&entry.second);
        }
    }
    return result;
}

std::size_t CharacterPartCatalog::GetPartCount() const {
    return mParts.size();
}

std::vector<CharacterPartDefinition> CharacterPartCatalog::GetAllParts() const {
    std::vector<CharacterPartDefinition> result;
    result.reserve(mParts.size());
    for (const auto& entry : mParts) {
        result.push_back(entry.second);
    }
    return result;
}

void CharacterPartCatalog::Clear() {
    mParts.clear();
}

bool CreateCharacterPartMeshFragment(std::uint16_t sourceLimbIndex,
                                     CharacterAttachmentPoint targetAttachment,
                                     const CharacterBounds& sourceBounds,
                                     const CharacterBounds& targetBounds,
                                     const Vec3& sourceAnchor,
                                     const Vec3& targetAnchor,
                                     const Vec3& rotationOffsetRadians,
                                     CharacterPartMeshFragment& output) {
    if (sourceLimbIndex == 0U || !IsValidAttachment(targetAttachment)) {
        return false;
    }

    CharacterPartMeshFragment candidate{};
    candidate.sourceLimbIndex = sourceLimbIndex;
    candidate.targetAttachment = targetAttachment;
    candidate.sourceBounds = sourceBounds;
    candidate.targetBounds = targetBounds;
    candidate.sourceAnchor = sourceAnchor;
    candidate.targetAnchor = targetAnchor;
    candidate.rotationOffsetRadians = rotationOffsetRadians;

    CharacterFitTransform validation{};
    if (!ComputeCharacterFitTransform(candidate, validation)) {
        return false;
    }

    output = candidate;
    return true;
}

bool ComputeCharacterFitTransform(const CharacterPartMeshFragment& fragment,
                                  CharacterFitTransform& output) {
    Vec3 sourceExtent{};
    Vec3 targetExtent{};
    float maximumContainedScale = 0.0F;
    if (!IsValidBounds(fragment.sourceBounds, sourceExtent) ||
        !IsValidBounds(fragment.targetBounds, targetExtent) ||
        !IsFiniteVec3(fragment.sourceAnchor) || !IsFiniteVec3(fragment.targetAnchor) ||
        !IsFiniteVec3(fragment.rotationOffsetRadians) ||
        !GetMaximumContainedScale(fragment.sourceBounds, fragment.targetBounds,
                                  fragment.sourceAnchor, fragment.targetAnchor,
                                  fragment.rotationOffsetRadians, maximumContainedScale)) {
        return false;
    }

    // Uniform scale is bounded by every rotated source-bound corner measured
    // from the donor anchor and every available margin around the target anchor.
    const float scale = std::min(maximumContainedScale, kMaximumFitScale);
    if (!IsFinite(scale) || scale < kMinimumFitScale) {
        return false;
    }

    const Vec3 scaledSourceAnchor{
        fragment.sourceAnchor.x * scale,
        fragment.sourceAnchor.y * scale,
        fragment.sourceAnchor.z * scale,
    };
    const Vec3 rotatedSourceAnchor = RotateEulerXYZ(scaledSourceAnchor,
                                                     fragment.rotationOffsetRadians);

    CharacterFitTransform fit{};
    fit.scale = {scale, scale, scale};
    fit.rotationRadians = fragment.rotationOffsetRadians;
    fit.translation = {
        fragment.targetAnchor.x - rotatedSourceAnchor.x,
        fragment.targetAnchor.y - rotatedSourceAnchor.y,
        fragment.targetAnchor.z - rotatedSourceAnchor.z,
    };
    if (!IsFiniteVec3(fit.translation)) {
        return false;
    }

    output = fit;
    return true;
}

bool ValidateCharacterAppearance(const CharacterAppearance& appearance,
                                 CharacterAge age,
                                 const CharacterPartCatalog& catalog) {
    const std::uint8_t ageMask = GetAgeMask(age);
    if (ageMask == 0U) {
        return false;
    }

    for (std::size_t slotIndex = 0U; slotIndex < appearance.partIds.size(); ++slotIndex) {
        const std::uint16_t partId = appearance.partIds[slotIndex];
        if (partId == kNoCharacterPart) {
            continue;
        }

        const CharacterPartDefinition* definition = catalog.FindPart(partId);
        if (definition == nullptr ||
            static_cast<std::size_t>(definition->slot) != slotIndex ||
            (definition->supportedAgeMask & ageMask) == 0U) {
            return false;
        }
    }
    return true;
}

bool BuildCharacterAssembly(const CharacterAppearance& appearance,
                            CharacterAge age,
                            const CharacterPartCatalog& catalog,
                            CharacterAssembly& output) {
    output.meshes.clear();
    if (!ValidateCharacterAppearance(appearance, age, catalog)) {
        return false;
    }

    for (std::size_t slotIndex = 0U; slotIndex < appearance.partIds.size(); ++slotIndex) {
        const std::uint16_t partId = appearance.partIds[slotIndex];
        if (partId == kNoCharacterPart) {
            continue;
        }

        const CharacterPartDefinition* definition = catalog.FindPart(partId);
        if (definition == nullptr) {
            output.meshes.clear();
            return false;
        }

        for (const CharacterPartMeshFragment& fragment : definition->meshes) {
            CharacterFitTransform fit{};
            if (!ComputeCharacterFitTransform(fragment, fit)) {
                output.meshes.clear();
                return false;
            }
            ResolvedCharacterMesh resolved{};
            resolved.partId = definition->id;
            resolved.slot = definition->slot;
            resolved.targetAttachment = fragment.targetAttachment;
            resolved.replaceTargetLimb = fragment.replaceTargetLimb;
            resolved.sourceModelName = fragment.sourceModelName.empty()
                                           ? definition->sourceModelName
                                           : fragment.sourceModelName;
            resolved.sourceSkeletonPath = fragment.sourceSkeletonPath.empty()
                                              ? definition->sourceSkeletonPath
                                              : fragment.sourceSkeletonPath;
            resolved.sourceLimbIndex = fragment.sourceLimbIndex;
            resolved.sourceDisplayListPath = fragment.sourceDisplayListPath;
            resolved.secondaryDisplayListPath = fragment.secondaryDisplayListPath;
            resolved.fit = fit;
            output.meshes.push_back(std::move(resolved));
        }
    }
    return true;
}

const char* GetCharacterPartSlotName(CharacterPartSlot slot) {
    static constexpr const char* kNames[kCharacterPartSlotCount] = {
        "Head", "Hair", "Face", "Headgear", "Torso", "Waist",
        "Left shoulder", "Right shoulder", "Left arm", "Right arm",
        "Left hand", "Right hand", "Left leg", "Right leg",
        "Left foot", "Right foot", "Back accessory", "Front accessory",
    };
    return IsValidSlot(slot) ? kNames[static_cast<std::size_t>(slot)] : "Unknown";
}

const char* GetCharacterAttachmentPointName(CharacterAttachmentPoint point) {
    static constexpr const char* kNames[] = {
        "Head", "Hat", "Upper torso", "Waist",
        "Left shoulder", "Left forearm", "Left hand",
        "Right shoulder", "Right forearm", "Right hand",
        "Left thigh", "Left shin", "Left foot",
        "Right thigh", "Right shin", "Right foot",
        "Back", "Front",
    };
    const auto index = static_cast<std::size_t>(point);
    return index < (sizeof(kNames) / sizeof(kNames[0])) ? kNames[index] : "Unknown";
}

} // namespace party
