#pragma once

#include "party/Types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace party {

constexpr std::uint16_t kNoCharacterPart = 0U;
constexpr std::uint8_t kCharacterSupportsChild = 1U << 0U;
constexpr std::uint8_t kCharacterSupportsAdult = 1U << 1U;
constexpr std::size_t kCharacterPartSlotCount = 18U;

enum class CharacterAge : std::uint8_t {
    Child,
    Adult,
};

enum class CharacterPartSlot : std::uint8_t {
    Head,
    Hair,
    Face,
    Headgear,
    Torso,
    Waist,
    LeftShoulder,
    RightShoulder,
    LeftArm,
    RightArm,
    LeftHand,
    RightHand,
    LeftLeg,
    RightLeg,
    LeftFoot,
    RightFoot,
    BackAccessory,
    FrontAccessory,
    Count,
};

enum class CharacterAttachmentPoint : std::uint8_t {
    Head,
    Hat,
    UpperTorso,
    Waist,
    LeftShoulder,
    LeftForearm,
    LeftHand,
    RightShoulder,
    RightForearm,
    RightHand,
    LeftThigh,
    LeftShin,
    LeftFoot,
    RightThigh,
    RightShin,
    RightFoot,
    Back,
    Front,
    Count,
};

struct CharacterBounds {
    Vec3 minimum{};
    Vec3 maximum{};
};

struct CharacterFitTransform {
    Vec3 translation{};
    Vec3 rotationRadians{};
    Vec3 scale{1.0F, 1.0F, 1.0F};
};

struct CharacterPartMeshFragment {
    // Uses the same one-based limb index passed to Shipwright's limb draw hook.
    std::uint16_t sourceLimbIndex = 0U;
    // A composite part may source each mesh fragment from a different donor rig.
    std::string sourceModelName{};
    std::string sourceSkeletonPath{};
    CharacterAttachmentPoint targetAttachment = CharacterAttachmentPoint::Head;
    bool replaceTargetLimb = true;
    CharacterBounds sourceBounds{};
    CharacterBounds targetBounds{};
    // Concrete OTR mesh paths are retained so the Shipwright adapter can load
    // the exact donor display list without reverse-resolving a limb at draw time.
    std::string sourceDisplayListPath{};
    std::string secondaryDisplayListPath{};
    Vec3 sourceAnchor{};
    Vec3 targetAnchor{};
    Vec3 rotationOffsetRadians{};
};

struct CharacterPartDefinition {
    std::uint16_t id = kNoCharacterPart;
    CharacterPartSlot slot = CharacterPartSlot::Head;
    std::string displayName{};
    std::string sourceModelName{};
    std::string sourceSkeletonPath{};
    std::uint8_t supportedAgeMask = kCharacterSupportsChild | kCharacterSupportsAdult;
    std::vector<CharacterPartMeshFragment> meshes{};
};

struct CharacterAppearance {
    // One model part can be selected for each slot. Zero means use Link's base mesh.
    std::array<std::uint16_t, kCharacterPartSlotCount> partIds{};
};

struct ResolvedCharacterMesh {
    std::uint16_t partId = kNoCharacterPart;
    CharacterPartSlot slot = CharacterPartSlot::Head;
    CharacterAttachmentPoint targetAttachment = CharacterAttachmentPoint::Head;
    bool replaceTargetLimb = true;
    std::string sourceModelName{};
    std::string sourceSkeletonPath{};
    std::uint16_t sourceLimbIndex = 0U;
    std::string sourceDisplayListPath{};
    std::string secondaryDisplayListPath{};
    CharacterFitTransform fit{};
};

struct CharacterAssembly {
    // The original Link skeleton remains the animation and attachment rig.
    std::vector<ResolvedCharacterMesh> meshes{};
};

class CharacterPartCatalog {
  public:
    bool RegisterPart(CharacterPartDefinition definition);
    const CharacterPartDefinition* FindPart(std::uint16_t id) const;
    std::vector<const CharacterPartDefinition*> GetPartsForSlot(CharacterPartSlot slot) const;
    std::size_t GetPartCount() const;
    std::vector<CharacterPartDefinition> GetAllParts() const;
    void Clear();

  private:
    std::map<std::uint16_t, CharacterPartDefinition> mParts{};
};

bool CreateCharacterPartMeshFragment(std::uint16_t sourceLimbIndex,
                                     CharacterAttachmentPoint targetAttachment,
                                     const CharacterBounds& sourceBounds,
                                     const CharacterBounds& targetBounds,
                                     const Vec3& sourceAnchor,
                                     const Vec3& targetAnchor,
                                     const Vec3& rotationOffsetRadians,
                                     CharacterPartMeshFragment& output);
bool ComputeCharacterFitTransform(const CharacterPartMeshFragment& fragment,
                                  CharacterFitTransform& output);
bool ValidateCharacterAppearance(const CharacterAppearance& appearance,
                                 CharacterAge age,
                                 const CharacterPartCatalog& catalog);
bool BuildCharacterAssembly(const CharacterAppearance& appearance,
                            CharacterAge age,
                            const CharacterPartCatalog& catalog,
                            CharacterAssembly& output);

const char* GetCharacterPartSlotName(CharacterPartSlot slot);
const char* GetCharacterAttachmentPointName(CharacterAttachmentPoint point);

} // namespace party
