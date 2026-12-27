#include "party/CharacterCustomization.hpp"

#include <cassert>
#include <cmath>
#include <limits>

namespace {

party::CharacterPartDefinition MakeHeadPart(std::uint16_t id = 101U) {
    using namespace party;
    CharacterPartDefinition definition{};
    definition.id = id;
    definition.slot = CharacterPartSlot::Head;
    definition.displayName = "Goron head";
    definition.sourceModelName = "object_goron";
    definition.sourceSkeletonPath = "__OTR__objects/object_goron/gGoronSkel";
    definition.supportedAgeMask = kCharacterSupportsAdult;
    CharacterPartMeshFragment mesh{};
    mesh.sourceLimbIndex = 3U;
    mesh.targetAttachment = CharacterAttachmentPoint::Head;
    mesh.sourceBounds.minimum = {-20.0F, -30.0F, -18.0F};
    mesh.sourceBounds.maximum = {20.0F, 30.0F, 18.0F};
    mesh.targetBounds.minimum = {-15.0F, -22.0F, -14.0F};
    mesh.targetBounds.maximum = {15.0F, 22.0F, 14.0F};
    mesh.replaceTargetLimb = true;
    mesh.sourceModelName = "object_goron";
    mesh.sourceSkeletonPath = "objects/object_goron/gGoronSkel";
    mesh.sourceDisplayListPath = "objects/object_goron/gGoronHeadDL";
    mesh.secondaryDisplayListPath = "objects/object_goron/gGoronHeadLOD_DL";
    mesh.sourceAnchor = {0.0F, 0.0F, 0.0F};
    mesh.targetAnchor = {0.0F, 0.0F, 0.0F};
    mesh.rotationOffsetRadians = {0.0F, 0.0F, 0.0F};
    definition.meshes.push_back(mesh);
    return definition;
}

} // namespace

int main() {
    using namespace party;

    CharacterPartCatalog catalog;
    assert(catalog.RegisterPart(MakeHeadPart()));
    assert(catalog.GetPartCount() == 1U);
    assert(catalog.FindPart(101U) != nullptr);
    assert(catalog.FindPart(999U) == nullptr);
    assert(catalog.GetPartsForSlot(CharacterPartSlot::Head).size() == 1U);
    assert(catalog.GetPartsForSlot(CharacterPartSlot::Torso).empty());
    assert(!catalog.RegisterPart(MakeHeadPart()));

    CharacterAppearance appearance{};
    appearance.partIds[static_cast<std::size_t>(CharacterPartSlot::Head)] = 101U;
    assert(ValidateCharacterAppearance(appearance, CharacterAge::Adult, catalog));
    assert(!ValidateCharacterAppearance(appearance, CharacterAge::Child, catalog));

    CharacterAssembly assembly{};
    assert(BuildCharacterAssembly(appearance, CharacterAge::Adult, catalog, assembly));
    assert(assembly.meshes.size() == 1U);
    assert(assembly.meshes[0].partId == 101U);
    assert(assembly.meshes[0].slot == CharacterPartSlot::Head);
    assert(assembly.meshes[0].sourceLimbIndex == 3U);
    assert(assembly.meshes[0].targetAttachment == CharacterAttachmentPoint::Head);
    assert(assembly.meshes[0].sourceModelName == "object_goron");
    assert(assembly.meshes[0].sourceSkeletonPath == "objects/object_goron/gGoronSkel");
    assert(assembly.meshes[0].sourceDisplayListPath == "objects/object_goron/gGoronHeadDL");
    assert(assembly.meshes[0].secondaryDisplayListPath == "objects/object_goron/gGoronHeadLOD_DL");
    assert(std::fabs(assembly.meshes[0].fit.scale.x - (44.0F / 60.0F)) < 0.0001F);
    assert(std::fabs(assembly.meshes[0].fit.translation.x) < 0.0001F);
    assert(std::fabs(assembly.meshes[0].fit.translation.y) < 0.0001F);
    assert(std::fabs(assembly.meshes[0].fit.rotationRadians.y) < 0.0001F);

    CharacterPartDefinition compositePart = MakeHeadPart(102U);
    CharacterPartMeshFragment secondDonor = compositePart.meshes.front();
    secondDonor.sourceLimbIndex = 8U;
    secondDonor.sourceModelName = "object_gerudo";
    secondDonor.sourceSkeletonPath = "objects/object_gerudo/gGerudoSkel";
    secondDonor.targetAttachment = CharacterAttachmentPoint::LeftShoulder;
    secondDonor.replaceTargetLimb = false;
    secondDonor.sourceDisplayListPath = "objects/object_gerudo/gGerudoShoulderDL";
    secondDonor.secondaryDisplayListPath.clear();
    compositePart.displayName = "Composite armour";
    compositePart.sourceModelName = "composite";
    compositePart.sourceSkeletonPath.clear();
    compositePart.meshes.push_back(secondDonor);
    assert(catalog.RegisterPart(compositePart));
    CharacterAppearance compositeAppearance{};
    compositeAppearance.partIds[static_cast<std::size_t>(CharacterPartSlot::Head)] = 102U;
    CharacterAssembly compositeAssembly{};
    assert(BuildCharacterAssembly(compositeAppearance, CharacterAge::Adult,
                                  catalog, compositeAssembly));
    assert(compositeAssembly.meshes.size() == 2U);
    assert(compositeAssembly.meshes[0].sourceSkeletonPath !=
           compositeAssembly.meshes[1].sourceSkeletonPath);
    assert(compositeAssembly.meshes[1].sourceModelName == "object_gerudo");
    assert(!compositeAssembly.meshes[1].replaceTargetLimb);
    assert(compositeAssembly.meshes[1].sourceDisplayListPath ==
           "objects/object_gerudo/gGerudoShoulderDL");

    CharacterFitTransform fit{};
    CharacterPartMeshFragment generatedFragment{};
    const CharacterPartMeshFragment sourceFragment = MakeHeadPart().meshes[0];
    assert(CreateCharacterPartMeshFragment(
        7U, CharacterAttachmentPoint::UpperTorso,
        sourceFragment.sourceBounds, sourceFragment.targetBounds,
        sourceFragment.sourceAnchor, sourceFragment.targetAnchor,
        sourceFragment.rotationOffsetRadians, generatedFragment));
    assert(generatedFragment.sourceLimbIndex == 7U);
    assert(generatedFragment.targetAttachment == CharacterAttachmentPoint::UpperTorso);
    assert(std::fabs(generatedFragment.sourceBounds.maximum.y -
                     sourceFragment.sourceBounds.maximum.y) < 0.0001F);

    CharacterPartMeshFragment unchangedFragment = generatedFragment;
    assert(!CreateCharacterPartMeshFragment(
        0U, CharacterAttachmentPoint::Head,
        sourceFragment.sourceBounds, sourceFragment.targetBounds,
        sourceFragment.sourceAnchor, sourceFragment.targetAnchor,
        sourceFragment.rotationOffsetRadians, generatedFragment));
    assert(generatedFragment.sourceLimbIndex == unchangedFragment.sourceLimbIndex);
    assert(!CreateCharacterPartMeshFragment(
        7U, CharacterAttachmentPoint::Count,
        sourceFragment.sourceBounds, sourceFragment.targetBounds,
        sourceFragment.sourceAnchor, sourceFragment.targetAnchor,
        sourceFragment.rotationOffsetRadians, generatedFragment));

    CharacterPartDefinition missingMeshPath = MakeHeadPart(104U);
    missingMeshPath.meshes[0].sourceDisplayListPath.clear();
    assert(!catalog.RegisterPart(missingMeshPath));

    CharacterPartMeshFragment rotatedFragment = MakeHeadPart().meshes[0];
    rotatedFragment.sourceAnchor = {10.0F, 4.0F, 0.0F};
    rotatedFragment.targetAnchor = {0.0F, 10.0F, 0.0F};
    rotatedFragment.rotationOffsetRadians.y = 1.57079632679F;
    assert(ComputeCharacterFitTransform(rotatedFragment, fit));
    const float expectedRotatedScale = 12.0F / 26.0F;
    assert(std::fabs(fit.scale.x - expectedRotatedScale) < 0.0001F);
    assert(std::fabs(fit.translation.x) < 0.0001F);
    assert(std::fabs(fit.translation.y - (10.0F - 4.0F * expectedRotatedScale)) < 0.0001F);
    assert(std::fabs(fit.translation.z - 10.0F * expectedRotatedScale) < 0.0001F);

    CharacterAppearance invalidSlot = appearance;
    invalidSlot.partIds[static_cast<std::size_t>(CharacterPartSlot::Torso)] = 101U;
    assert(!ValidateCharacterAppearance(invalidSlot, CharacterAge::Adult, catalog));
    assert(!BuildCharacterAssembly(invalidSlot, CharacterAge::Adult, catalog, assembly));
    assert(assembly.meshes.empty());

    CharacterAppearance unknownPart = appearance;
    unknownPart.partIds[static_cast<std::size_t>(CharacterPartSlot::Head)] = 65535U;
    assert(!ValidateCharacterAppearance(unknownPart, CharacterAge::Adult, catalog));

    CharacterPartMeshFragment invalidBounds{};
    invalidBounds.sourceBounds.minimum = {0.0F, 0.0F, 0.0F};
    invalidBounds.sourceBounds.maximum = {0.0F, 2.0F, 2.0F};
    invalidBounds.targetBounds.minimum = {-1.0F, -1.0F, -1.0F};
    invalidBounds.targetBounds.maximum = {1.0F, 1.0F, 1.0F};
    assert(!ComputeCharacterFitTransform(invalidBounds, fit));

    CharacterPartMeshFragment invalidScale = MakeHeadPart().meshes[0];
    invalidScale.targetBounds.minimum = {-1.0F, -1.0F, -1.0F};
    invalidScale.targetBounds.maximum = {1.0F, 1.0F, 1.0F};
    assert(!ComputeCharacterFitTransform(invalidScale, fit));

    CharacterPartMeshFragment nonFinite = MakeHeadPart().meshes[0];
    nonFinite.sourceAnchor.x = std::numeric_limits<float>::quiet_NaN();
    assert(!ComputeCharacterFitTransform(nonFinite, fit));

    CharacterPartDefinition invalidDefinition = MakeHeadPart(105U);
    invalidDefinition.meshes[0].sourceSkeletonPath.clear();
    invalidDefinition.sourceSkeletonPath.clear();
    assert(!catalog.RegisterPart(invalidDefinition));

    CharacterPartDefinition multiMesh = MakeHeadPart(103U);
    CharacterPartMeshFragment secondMesh = multiMesh.meshes.front();
    secondMesh.sourceLimbIndex = 4U;
    secondMesh.targetAttachment = CharacterAttachmentPoint::Hat;
    multiMesh.meshes.push_back(secondMesh);
    assert(catalog.RegisterPart(multiMesh));

    CharacterAppearance assembledAccessory{};
    assembledAccessory.partIds[static_cast<std::size_t>(CharacterPartSlot::Head)] = 103U;
    assert(BuildCharacterAssembly(assembledAccessory, CharacterAge::Adult, catalog, assembly));
    assert(assembly.meshes.size() == 2U);
    assert(assembly.meshes[0].sourceLimbIndex == 3U);
    assert(assembly.meshes[1].sourceLimbIndex == 4U);
    assert(assembly.meshes[1].targetAttachment == CharacterAttachmentPoint::Hat);

    assert(std::string(GetCharacterPartSlotName(CharacterPartSlot::BackAccessory)) == "Back accessory");
    assert(std::string(GetCharacterAttachmentPointName(CharacterAttachmentPoint::RightFoot)) == "Right foot");

    catalog.Clear();
    assert(catalog.GetPartCount() == 0U);
    return 0;
}
