#include "party/CharacterCustomizationPersistence.hpp"

#include <cassert>
#include <cmath>
#include <limits>
#include <string>

namespace {

party::CharacterPartDefinition MakePersistedPart() {
    using namespace party;
    CharacterPartDefinition part{};
    part.id = 201U;
    part.slot = CharacterPartSlot::Head;
    part.displayName = "Máscara\t\"Goron\"\n%";
    part.sourceModelName = "object_goron";
    part.sourceSkeletonPath = "objects/object_goron/gGoronSkel";
    part.supportedAgeMask = kCharacterSupportsAdult;

    CharacterPartMeshFragment fragment{};
    fragment.sourceLimbIndex = 3U;
    fragment.targetAttachment = CharacterAttachmentPoint::Head;
    fragment.replaceTargetLimb = false;
    fragment.sourceModelName = "object_goron";
    fragment.sourceSkeletonPath = "objects/object_goron/gGoronSkel";
    fragment.sourceDisplayListPath = "objects/object_goron/gGoronHeadDL";
    fragment.secondaryDisplayListPath = "objects/object_goron/gGoronHeadLOD_DL";
    fragment.sourceBounds.minimum = {-20.0F, -30.0F, -18.0F};
    fragment.sourceBounds.maximum = {20.0F, 30.0F, 18.0F};
    fragment.targetBounds.minimum = {-15.0F, -22.0F, -14.0F};
    fragment.targetBounds.maximum = {15.0F, 22.0F, 14.0F};
    fragment.sourceAnchor = {1.25F, -2.5F, 3.75F};
    fragment.targetAnchor = {0.5F, 1.0F, -0.25F};
    fragment.rotationOffsetRadians = {0.1F, -0.2F, 0.3F};
    part.meshes.push_back(fragment);
    return part;
}

} // namespace

int main() {
    using namespace party;

    CharacterCustomizationSaveData data{};
    data.parts.push_back(MakePersistedPart());
    data.ages[0] = CharacterAge::Adult;
    data.appearances[0].partIds[static_cast<std::size_t>(CharacterPartSlot::Head)] = 201U;

    CharacterPartDefinition composite = MakePersistedPart();
    composite.id = 202U;
    composite.displayName = "Composite";
    composite.slot = CharacterPartSlot::BackAccessory;
    composite.supportedAgeMask = kCharacterSupportsChild | kCharacterSupportsAdult;
    composite.meshes[0].targetAttachment = CharacterAttachmentPoint::Back;
    composite.meshes[0].replaceTargetLimb = true;
    composite.meshes[0].sourceLimbIndex = 9U;
    composite.meshes[0].sourceModelName = "object_gerudo";
    composite.meshes[0].sourceSkeletonPath = "objects/object_gerudo/gGerudoSkel";
    composite.meshes[0].sourceDisplayListPath = "objects/object_gerudo/gGerudoCapeDL";
    data.parts.push_back(composite);
    data.appearances[0].partIds[static_cast<std::size_t>(CharacterPartSlot::BackAccessory)] = 202U;

    data.ages[1] = CharacterAge::Child;
    data.appearances[1].partIds[static_cast<std::size_t>(CharacterPartSlot::BackAccessory)] = 202U;
    data.ages[2] = CharacterAge::Adult;
    data.appearances[2].partIds[static_cast<std::size_t>(CharacterPartSlot::Head)] = 201U;
    data.ages[3] = CharacterAge::Child;
    data.appearances[3].partIds[static_cast<std::size_t>(CharacterPartSlot::BackAccessory)] = 202U;

    std::string serialized = "sentinel";
    assert(SerializeCharacterCustomizationSaveData(data, serialized));
    assert(serialized.find("O4T_CUSTOMIZATION\t1\n") == 0U);
    assert(serialized.find("%09") != std::string::npos);
    assert(serialized.find("%0A") != std::string::npos);
    assert(serialized.find("%25") != std::string::npos);

    CharacterCustomizationSaveData restored{};
    assert(DeserializeCharacterCustomizationSaveData(serialized, restored));
    assert(restored.parts.size() == 2U);
    assert(restored.parts[0].displayName == data.parts[0].displayName);
    assert(restored.parts[0].meshes.size() == 1U);
    assert(restored.parts[0].meshes[0].sourceDisplayListPath ==
           data.parts[0].meshes[0].sourceDisplayListPath);
    assert(!restored.parts[0].meshes[0].replaceTargetLimb);
    assert(std::fabs(restored.parts[0].meshes[0].rotationOffsetRadians.y -
                     data.parts[0].meshes[0].rotationOffsetRadians.y) < 0.000001F);
    assert(restored.parts[1].slot == CharacterPartSlot::BackAccessory);
    assert(restored.parts[1].meshes[0].sourceSkeletonPath ==
           "objects/object_gerudo/gGerudoSkel");
    assert(restored.appearances[0].partIds ==
           data.appearances[0].partIds);
    assert(restored.ages[0] == CharacterAge::Adult);
    for (std::size_t playerSlot = 0U; playerSlot < kCharacterCustomizationPlayerCount; ++playerSlot) {
        assert(restored.appearances[playerSlot].partIds == data.appearances[playerSlot].partIds);
        assert(restored.ages[playerSlot] == data.ages[playerSlot]);
    }

    CharacterCustomizationSaveData unchanged{};
    unchanged.ages[2] = CharacterAge::Adult;
    const CharacterCustomizationSaveData before = unchanged;
    assert(!DeserializeCharacterCustomizationSaveData(
        "O4T_CUSTOMIZATION\t99\nEND\n", unchanged));
    assert(unchanged.ages[2] == before.ages[2]);
    assert(unchanged.parts.empty());

    std::string unchangedOutput = "keep-me";
    CharacterCustomizationSaveData invalid = data;
    invalid.parts[0].meshes[0].sourceAnchor.x =
        std::numeric_limits<float>::quiet_NaN();
    assert(!SerializeCharacterCustomizationSaveData(invalid, unchangedOutput));
    assert(unchangedOutput == "keep-me");

    std::string malformed = serialized;
    const std::size_t end = malformed.find("END\n");
    assert(end != std::string::npos);
    malformed.replace(end, 4U, "BROKEN\n");
    CharacterCustomizationSaveData preserved{};
    preserved.ages[3] = CharacterAge::Adult;
    assert(!DeserializeCharacterCustomizationSaveData(malformed, preserved));
    assert(preserved.ages[3] == CharacterAge::Adult);
    assert(preserved.parts.empty());

    CharacterCustomizationSaveData emptyData{};
    std::string emptySerialized;
    assert(SerializeCharacterCustomizationSaveData(emptyData, emptySerialized));
    CharacterCustomizationSaveData emptyRestored{};
    assert(DeserializeCharacterCustomizationSaveData(emptySerialized, emptyRestored));
    assert(emptyRestored.parts.empty());

    return 0;
}
