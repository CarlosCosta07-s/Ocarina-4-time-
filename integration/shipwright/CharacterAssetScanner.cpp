#include "CharacterAssetScanner.hpp"

#include "soh/ResourceManagerHelpers.h"
#include "soh/resource/type/Skeleton.h"
#include "soh/resource/type/SkeletonLimb.h"
#include "soh/resource/type/SohResourceType.h"

#include <ship/resource/Resource.h>
#include <fast/resource/ResourceType.h>
#include <fast/resource/type/DisplayList.h>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <unordered_set>

namespace Ocarina4Time {
namespace {

constexpr const char* kObjectResourceSearchMasks[] = {"objects/*", "alt/objects/*"};
constexpr std::size_t kMaximumIndexedResources = 100000U;
constexpr std::size_t kMaximumSkeletonCandidates = 1024U;
constexpr std::size_t kMaximumStaticMeshCandidates = 4096U;
constexpr std::size_t kMaximumLimbsPerSkeleton = 255U;

CharacterAssetScanResult sCharacterAssetScanResult{};

bool EndsWith(const std::string& value, const char* suffix) {
    const std::string suffixValue(suffix);
    return value.size() >= suffixValue.size() &&
           value.compare(value.size() - suffixValue.size(), suffixValue.size(), suffixValue) == 0;
}

std::string NormalizeResourcePath(const char* rawPath) {
    if (rawPath == nullptr) {
        return {};
    }

    std::string path(rawPath);
    constexpr const char* kOtrPrefix = "__OTR__";
    if (path.compare(0U, 7U, kOtrPrefix) == 0) {
        path.erase(0U, 7U);
    }
    return path;
}

std::string MakeDisplayName(const std::string& resourcePath) {
    const std::size_t slash = resourcePath.find_last_of('/');
    std::string name = slash == std::string::npos ? resourcePath : resourcePath.substr(slash + 1U);
    if (EndsWith(name, "Skel")) {
        name.resize(name.size() - 4U);
    }
    if (!name.empty() && name.front() == 'g') {
        name.erase(name.begin());
    }
    return name.empty() ? resourcePath : name;
}

std::string MakeStaticMeshDisplayName(const std::string& resourcePath) {
    const std::size_t slash = resourcePath.find_last_of('/');
    std::string name = slash == std::string::npos ? resourcePath : resourcePath.substr(slash + 1U);
    if (EndsWith(name, "DList")) {
        name.resize(name.size() - 5U);
    } else if (EndsWith(name, "DL")) {
        name.resize(name.size() - 2U);
    }
    if (!name.empty() && name.front() == 'g') {
        name.erase(name.begin());
    }
    return name.empty() ? resourcePath : name;
}

std::string GetObjectFolder(const std::string& resourcePath) {
    const std::size_t slash = resourcePath.find_last_of('/');
    return slash == std::string::npos ? std::string{} : resourcePath.substr(0U, slash);
}

CharacterAssetSkeletonKind ConvertSkeletonKind(SOH::SkeletonType type) {
    switch (type) {
        case SOH::SkeletonType::Normal:
            return CharacterAssetSkeletonKind::Normal;
        case SOH::SkeletonType::Flex:
            return CharacterAssetSkeletonKind::Flex;
        case SOH::SkeletonType::Curve:
            return CharacterAssetSkeletonKind::Curve;
    }
    return CharacterAssetSkeletonKind::Unknown;
}

CharacterAssetLimbKind ConvertLimbKind(SOH::LimbType type) {
    switch (type) {
        case SOH::LimbType::Standard:
            return CharacterAssetLimbKind::Standard;
        case SOH::LimbType::LOD:
            return CharacterAssetLimbKind::Lod;
        case SOH::LimbType::Skin:
            return CharacterAssetLimbKind::Skin;
        case SOH::LimbType::Curve:
            return CharacterAssetLimbKind::Curve;
        case SOH::LimbType::Invalid:
        case SOH::LimbType::Legacy:
        default:
            return CharacterAssetLimbKind::Unsupported;
    }
}

bool IsSkeletonResource(const std::shared_ptr<Ship::IResource>& resource) {
    return resource != nullptr && resource->GetInitData() != nullptr &&
           resource->GetInitData()->Type == static_cast<std::uint32_t>(SOH::ResourceType::SOH_Skeleton);
}

bool IsSkeletonLimbResource(const std::shared_ptr<Ship::IResource>& resource) {
    return resource != nullptr && resource->GetInitData() != nullptr &&
           resource->GetInitData()->Type == static_cast<std::uint32_t>(SOH::ResourceType::SOH_SkeletonLimb);
}

bool HasDisplayList(const SOH::SkeletonLimb& limb) {
    switch (limb.limbType) {
        case SOH::LimbType::Standard:
            return !limb.dListPtr.empty();
        case SOH::LimbType::LOD:
        case SOH::LimbType::Curve:
            return !limb.dListPtr.empty() || !limb.dList2Ptr.empty();
        case SOH::LimbType::Skin:
            if (limb.skinSegmentType == SOH::ZLimbSkinType::SkinType_DList) {
                return !limb.skinDList.empty();
            }
            if (limb.skinSegmentType == SOH::ZLimbSkinType::SkinType_4) {
                return !limb.skinDList2.empty();
            }
            return false;
        case SOH::LimbType::Invalid:
        case SOH::LimbType::Legacy:
        default:
            return false;
    }
}

CharacterAssetLimb BuildLimbRecord(const std::string& limbPath,
                                   std::uint16_t hookIndex,
                                   const SOH::SkeletonLimb& limb) {
    CharacterAssetLimb record{};
    record.hookLimbIndex = hookIndex;
    record.resourcePath = limbPath;
    record.kind = ConvertLimbKind(limb.limbType);
    record.hasDisplayList = HasDisplayList(limb);
    record.requiresSkinning = limb.limbType == SOH::LimbType::Skin;
    record.requiresSpecializedRenderer =
        limb.limbType == SOH::LimbType::Skin || limb.limbType == SOH::LimbType::Curve;

    switch (limb.limbType) {
        case SOH::LimbType::Standard:
        case SOH::LimbType::LOD:
        case SOH::LimbType::Curve:
            record.primaryDisplayListPath = limb.dListPtr;
            record.secondaryDisplayListPath = limb.dList2Ptr;
            break;
        case SOH::LimbType::Skin:
            if (limb.skinSegmentType == SOH::ZLimbSkinType::SkinType_DList) {
                record.primaryDisplayListPath = limb.skinDList;
            } else if (limb.skinSegmentType == SOH::ZLimbSkinType::SkinType_4) {
                record.primaryDisplayListPath = limb.skinDList2;
            }
            break;
        case SOH::LimbType::Invalid:
        case SOH::LimbType::Legacy:
        default:
            break;
    }

    record.jointX = limb.transX;
    record.jointY = limb.transY;
    record.jointZ = limb.transZ;
    return record;
}

bool IsLikelySkeletonPath(const std::string& path) {
    // OOT character and creature rigs follow the resource naming convention
    // g<Name>Skel. Non-skeleton objects are excluded before loading resources.
    return (path.rfind("objects/", 0U) == 0U || path.rfind("alt/objects/", 0U) == 0U) &&
           EndsWith(path, "Skel");
}

bool IsLikelyStaticDisplayListPath(const std::string& path) {
    return (path.rfind("objects/", 0U) == 0U || path.rfind("alt/objects/", 0U) == 0U) &&
           (EndsWith(path, "DL") || EndsWith(path, "DList"));
}

bool TryReadStaticDisplayList(const std::string& path, CharacterAssetStaticMesh& output) {
    std::shared_ptr<Ship::IResource> resource = ResourceMgr_GetResourceByNameHandlingMQ(path.c_str());
    if (resource == nullptr || resource->GetInitData() == nullptr ||
        resource->GetInitData()->Type != static_cast<std::uint32_t>(Fast::ResourceType::DisplayList)) {
        return false;
    }

    const auto* displayList = static_cast<const Fast::DisplayList*>(resource.get());
    if (displayList->Instructions.empty()) {
        return false;
    }

    CharacterAssetStaticMesh candidate{};
    candidate.resourcePath = path;
    candidate.displayName = MakeStaticMeshDisplayName(path);
    candidate.objectFolder = GetObjectFolder(path);
    candidate.instructionCount = displayList->Instructions.size();
    candidate.isCustomAsset = resource->GetInitData()->IsCustom;
    output = std::move(candidate);
    return true;
}


bool TryReadSkeleton(const std::string& path, CharacterAssetSkeleton& output) {
    std::shared_ptr<Ship::IResource> resource = ResourceMgr_GetResourceByNameHandlingMQ(path.c_str());
    if (!IsSkeletonResource(resource)) {
        return false;
    }

    auto* skeleton = static_cast<SOH::Skeleton*>(resource.get());
    if (skeleton->limbTable.empty() || skeleton->limbCount <= 0) {
        return false;
    }

    const std::size_t availableLimbCount = std::min({
        skeleton->limbTable.size(),
        static_cast<std::size_t>(skeleton->limbCount),
        kMaximumLimbsPerSkeleton,
    });
    if (availableLimbCount == 0U) {
        return false;
    }

    CharacterAssetSkeleton candidate{};
    candidate.resourcePath = path;
    candidate.displayName = MakeDisplayName(path);
    candidate.skeletonKind = ConvertSkeletonKind(skeleton->type);
    candidate.limbCount = static_cast<std::uint16_t>(availableLimbCount);

    candidate.limbs.reserve(candidate.limbCount);
    for (std::size_t limbIndex = 0U; limbIndex < availableLimbCount; ++limbIndex) {
        const std::string& limbPath = skeleton->limbTable[limbIndex];
        std::shared_ptr<Ship::IResource> limbResource =
            ResourceMgr_GetResourceByNameHandlingMQ(limbPath.c_str());
        if (!IsSkeletonLimbResource(limbResource)) {
            continue;
        }

        const auto* limb = static_cast<const SOH::SkeletonLimb*>(limbResource.get());
        // Shipwright's limb draw hooks use a one-based index: root segment 0
        // is passed to callbacks as limb 1.
        const std::uint16_t hookIndex = static_cast<std::uint16_t>(limbIndex + 1U);
        CharacterAssetLimb record = BuildLimbRecord(limbPath, hookIndex, *limb);
        if (record.hasDisplayList && !record.requiresSpecializedRenderer &&
            (record.kind == CharacterAssetLimbKind::Standard || record.kind == CharacterAssetLimbKind::Lod)) {
            ++candidate.drawableLimbCount;
        } else if (record.hasDisplayList && record.requiresSpecializedRenderer) {
            ++candidate.specializedLimbCount;
            if (record.requiresSkinning) {
                ++candidate.skinnedLimbCount;
            }
        }
        candidate.limbs.push_back(std::move(record));
    }

    // Keep rigs that contain at least one rigid display-list limb. Pure
    // effect/skin/unsupported rigs need a separate renderer and aren't offered
    // as immediate donor parts.
    if (candidate.drawableLimbCount == 0U) {
        return false;
    }

    output = std::move(candidate);
    return true;
}

void FreeListedFiles(char** files, int count) {
    if (files == nullptr) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        std::free(files[i]);
    }
    std::free(files);
}

} // namespace

void ScanCharacterAssetLibrary() {
    CharacterAssetScanResult scan{};
    std::vector<std::string> resourcePaths{};
    resourcePaths.reserve(4096U);
    bool readAnyIndex = false;

    for (const char* searchMask : kObjectResourceSearchMasks) {
        int fileCount = 0;
        char** files = ResourceMgr_ListFiles(searchMask, &fileCount);
        if (files == nullptr || fileCount <= 0) {
            FreeListedFiles(files, std::max(fileCount, 0));
            continue;
        }

        readAnyIndex = true;
        for (int index = 0; index < fileCount; ++index) {
            const std::string path = NormalizeResourcePath(files[index]);
            if (!path.empty()) {
                resourcePaths.push_back(path);
            }
            if (resourcePaths.size() >= kMaximumIndexedResources) {
                scan.truncated = true;
                break;
            }
        }
        FreeListedFiles(files, fileCount);

        if (resourcePaths.size() >= kMaximumIndexedResources) {
            break;
        }
    }

    if (!readAnyIndex || resourcePaths.empty()) {
        scan.scanned = true;
        scan.statusMessage = "Could not read a valid objects resource index.";
        sCharacterAssetScanResult = std::move(scan);
        return;
    }

    std::sort(resourcePaths.begin(), resourcePaths.end());
    resourcePaths.erase(std::unique(resourcePaths.begin(), resourcePaths.end()), resourcePaths.end());
    scan.examinedResourceCount = resourcePaths.size();

    // First pass: discover skeletons and collect the display-list resources
    // already referenced by their limbs.
    std::unordered_set<std::string> skeletonDisplayLists{};
    for (const std::string& path : resourcePaths) {
        if (!IsLikelySkeletonPath(path)) {
            continue;
        }

        if (scan.skeletons.size() >= kMaximumSkeletonCandidates) {
            scan.truncated = true;
            continue;
        }

        CharacterAssetSkeleton skeleton{};
        if (!TryReadSkeleton(path, skeleton)) {
            ++scan.rejectedSkeletonCount;
            continue;
        }

        for (const CharacterAssetLimb& limb : skeleton.limbs) {
            if (!limb.primaryDisplayListPath.empty()) {
                skeletonDisplayLists.insert(NormalizeResourcePath(limb.primaryDisplayListPath.c_str()));
            }
            if (!limb.secondaryDisplayListPath.empty()) {
                skeletonDisplayLists.insert(NormalizeResourcePath(limb.secondaryDisplayListPath.c_str()));
            }
        }
        scan.skeletons.push_back(std::move(skeleton));
    }

    // Second pass: list static display lists and show whether they are already
    // linked to an articulated skeleton or are only loose object resources.
    for (const std::string& path : resourcePaths) {
        if (!IsLikelyStaticDisplayListPath(path)) {
            continue;
        }

        if (scan.staticMeshes.size() >= kMaximumStaticMeshCandidates) {
            scan.truncated = true;
            break;
        }

        CharacterAssetStaticMesh staticMesh{};
        if (TryReadStaticDisplayList(path, staticMesh)) {
            staticMesh.referencedBySkeleton = skeletonDisplayLists.find(path) != skeletonDisplayLists.end();
            scan.staticMeshes.push_back(std::move(staticMesh));
        }
    }

    std::sort(scan.skeletons.begin(), scan.skeletons.end(),
              [](const CharacterAssetSkeleton& left, const CharacterAssetSkeleton& right) {
                  if (left.displayName != right.displayName) {
                      return left.displayName < right.displayName;
                  }
                  return left.resourcePath < right.resourcePath;
              });
    std::sort(scan.staticMeshes.begin(), scan.staticMeshes.end(),
              [](const CharacterAssetStaticMesh& left, const CharacterAssetStaticMesh& right) {
                  if (left.displayName != right.displayName) {
                      return left.displayName < right.displayName;
                  }
                  return left.resourcePath < right.resourcePath;
              });
    scan.scanned = true;
    scan.statusMessage = scan.skeletons.empty() && scan.staticMeshes.empty()
                             ? "No compatible skeletons or static display lists were found."
                             : "Character asset scan completed.";
    sCharacterAssetScanResult = std::move(scan);
}

const CharacterAssetScanResult& GetCharacterAssetScanResult() {
    return sCharacterAssetScanResult;
}

const char* GetCharacterAssetSkeletonKindName(CharacterAssetSkeletonKind kind) {
    switch (kind) {
        case CharacterAssetSkeletonKind::Normal:
            return "Normal";
        case CharacterAssetSkeletonKind::Flex:
            return "Flexible";
        case CharacterAssetSkeletonKind::Curve:
            return "Curve";
        case CharacterAssetSkeletonKind::Unknown:
        default:
            return "Unknown";
    }
}

const char* GetCharacterAssetLimbKindName(CharacterAssetLimbKind kind) {
    switch (kind) {
        case CharacterAssetLimbKind::Standard:
            return "Rigid";
        case CharacterAssetLimbKind::Lod:
            return "LOD";
        case CharacterAssetLimbKind::Skin:
            return "Skinned";
        case CharacterAssetLimbKind::Curve:
            return "Curve";
        case CharacterAssetLimbKind::Unsupported:
        default:
            return "Unsupported";
    }
}

} // namespace Ocarina4Time
