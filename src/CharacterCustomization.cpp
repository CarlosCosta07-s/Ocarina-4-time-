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
        definition.displayName.empty() || definition.sourceModelName.empty() ||
        definition.sourceSkeletonPath.empty() || definition.meshes.empty() ||
        definition.supportedAgeMask == 0U ||
        (definition.supportedAgeMask &
         static_cast<std::uint8_t>(~(kCharacterSupportsChild | kCharacterSupportsAdult))) != 0U) {
        return false;
    }

    for (const CharacterPartMeshFragment& fragment : definition.meshes) {
        CharacterFitTransform fit{};
        if (fragment.sourceLimbIndex == 0U || !IsValidAttachment(fragment.targetAttachment) ||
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

void CharacterPartCatalog::Clear() {
    mParts.clear();
}

bool ComputeCharacterFitTransform(const CharacterPartMeshFragment& fragment,
                                  CharacterFitTransform& output) {
    Vec3 sourceExtent{};
    Vec3 targetExtent{};
    if (!IsValidBounds(fragment.sourceBounds, sourceExtent) ||
        !IsValidBounds(fragment.targetBounds, targetExtent) ||
        !IsFiniteVec3(fragment.sourceAnchor) || !IsFiniteVec3(fragment.targetAnchor) ||
        !IsFiniteVec3(fragment.rotationOffsetRadians)) {
        return false;
    }

    // Uniform scaling preserves the donor mesh proportions. The minimum
    // axis ratio keeps the complete part inside the target Link attachment bounds.
    const float scale = std::min({
        targetExtent.x / sourceExtent.x,
        targetExtent.y / sourceExtent.y,
        targetExtent.z / sourceExtent.z,
    });
    if (!IsFinite(scale) || scale < kMinimumFitScale || scale > kMaximumFitScale) {
        return false;
    }

    CharacterFitTransform fit{};
    fit.scale = {scale, scale, scale};
    fit.rotationRadians = fragment.rotationOffsetRadians;
    fit.translation = {
        fragment.targetAnchor.x - fragment.sourceAnchor.x * scale,
        fragment.targetAnchor.y - fragment.sourceAnchor.y * scale,
        fragment.targetAnchor.z - fragment.sourceAnchor.z * scale,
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
            output.meshes.push_back({
                definition->id,
                definition->slot,
                fragment.targetAttachment,
                definition->sourceSkeletonPath,
                fragment.sourceLimbIndex,
                fit,
            });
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
