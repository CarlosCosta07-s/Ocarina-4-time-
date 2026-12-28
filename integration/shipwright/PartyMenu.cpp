#include "PartyRuntimeBridge.hpp"
#include "CharacterAssetScanner.hpp"
#include "CharacterModelRenderer.hpp"

#include "soh/ShipInit.hpp"
#include "soh/SohGui/MenuTypes.h"
#include "soh/SohGui/SohGui.hpp"
#include "soh/SohGui/SohMenu.h"
#include "soh/SohGui/UIWidgets.hpp"

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/window/Window.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

extern "C" {
#include "variables.h"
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
#define CVAR_PARTY_DEVELOPER_TOOLS CVAR_ENHANCEMENT("Ocarina4TimeDeveloperTools")
#define CVAR_PARTY_PARTS_ENABLED CVAR_ENHANCEMENT("Ocarina4TimePartsEnabled")

void SaveSettings() {
    Ship::Context* context = Ship::Context::GetRawInstance();
    if (context == nullptr || context->GetWindow() == nullptr ||
        context->GetWindow()->GetGui() == nullptr) {
        return;
    }
    context->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
}

bool IsValidRoomCode(const std::string& roomCode) {
    return roomCode.size() >= 4U && roomCode.size() <= 32U &&
           std::all_of(roomCode.begin(), roomCode.end(), [](unsigned char character) {
               return (character >= 'a' && character <= 'z') ||
                      (character >= 'A' && character <= 'Z') ||
                      (character >= '0' && character <= '9') || character == '-' || character == '_';
           });
}

void DrawCharacterPartCalibration(const CharacterAssetScanResult& scan,
                                      const CharacterAssetSkeleton& sourceSkeleton,
                                      int selectedLimbIndex) {
    if (sourceSkeleton.limbs.empty() ||
        selectedLimbIndex < 0 ||
        selectedLimbIndex >= static_cast<int>(sourceSkeleton.limbs.size())) {
        return;
    }

    static const char* kPartSlots[] = {
        "Head", "Hair", "Face", "Headgear", "Torso", "Waist",
        "Left shoulder", "Right shoulder", "Left arm", "Right arm",
        "Left hand", "Right hand", "Left leg", "Right leg",
        "Left foot", "Right foot", "Back accessory", "Front accessory",
    };
    static const char* kAttachments[] = {
        "Head", "Hat", "Upper torso", "Waist",
        "Left shoulder", "Left forearm", "Left hand",
        "Right shoulder", "Right forearm", "Right hand",
        "Left thigh", "Left shin", "Left foot",
        "Right thigh", "Right shin", "Right foot", "Back", "Front",
    };
    static const char* kAgeMasks[] = {"Child only", "Adult only", "Child + adult"};

    static int slotIndex = 0;
    static int attachmentIndex = 0;
    static int ageMaskIndex = 2;
    static std::uint16_t nextPartId = 1000U;
    static bool hasDraft = false;
    static party::CharacterPartDefinition draft{};
    static party::CharacterAppearance previewAppearance{};
    static int previewAgeIndex = -1;
    static int previewPlayerSlot = 0;
    static int previousPreviewPlayerSlot = -1;
    static char displayName[64] = "Custom part";
    static std::array<float, 3> targetMinimum{};
    static std::array<float, 3> targetMaximum{};
    static std::array<float, 3> sourceAnchor{};
    static std::array<float, 3> targetAnchor{};
    static std::array<float, 3> rotationDegrees{};
    static int previousSkeleton = -1;
    static int previousLimb = -1;
    static std::string statusMessage{};

    const CharacterAssetLimb& selectedLimb =
        sourceSkeleton.limbs[static_cast<std::size_t>(selectedLimbIndex)];
    if (sourceSkeleton.resourcePath != (previousSkeleton < 0
            ? std::string{}
            : scan.skeletons[static_cast<std::size_t>(std::clamp(
                  previousSkeleton, 0, static_cast<int>(scan.skeletons.size()) - 1))].resourcePath) ||
        selectedLimbIndex != previousLimb) {
        if (selectedLimb.vertexBounds.IsValid()) {
            sourceAnchor[0] = (selectedLimb.vertexBounds.minimum.x + selectedLimb.vertexBounds.maximum.x) * 0.5F;
            sourceAnchor[1] = (selectedLimb.vertexBounds.minimum.y + selectedLimb.vertexBounds.maximum.y) * 0.5F;
            sourceAnchor[2] = (selectedLimb.vertexBounds.minimum.z + selectedLimb.vertexBounds.maximum.z) * 0.5F;
        }
        previousLimb = selectedLimbIndex;
    }
    previousSkeleton = static_cast<int>(&sourceSkeleton - scan.skeletons.data());

    ImGui::SeparatorText("Calibrate and build a modular part");
    ImGui::TextWrapped(
        "Choose the Link slot and attachment, then enter target bounds in the selected Link limb's local space. "
        "The source limb must have complete measured bounds. Coordinates are not guessed.");
    ImGui::InputText("Part name##O4TPartName", displayName, sizeof(displayName));
    ImGui::Combo("Part slot##O4TPartSlot", &slotIndex, kPartSlots,
                  static_cast<int>(party::kCharacterPartSlotCount));
    ImGui::Combo("Link attachment##O4TPartAttachment", &attachmentIndex, kAttachments,
                  static_cast<int>(party::CharacterAttachmentPoint::Count));
    ImGui::Combo("Supported Link age##O4TPartAge", &ageMaskIndex, kAgeMasks, 3);
    const party::CharacterAge applyAge =
        gSaveContext.linkAge == LINK_AGE_ADULT ? party::CharacterAge::Adult : party::CharacterAge::Child;
    static const char* kPlayerSlots[] = {
        "Player 1 (Link)", "Player 2", "Player 3", "Player 4",
    };
    ImGui::Combo("Target player##O4TPartPlayer", &previewPlayerSlot,
                 kPlayerSlots, static_cast<int>(party::kMaxLocalPlayers));
    const int currentAgeIndex = applyAge == party::CharacterAge::Adult ? 1 : 0;
    if (previewAgeIndex != currentAgeIndex || previousPreviewPlayerSlot != previewPlayerSlot) {
        previewAppearance = {};
        party::CharacterAppearance savedAppearance{};
        party::CharacterAge savedAge = applyAge;
        if (GetPlayerCharacterAppearance(static_cast<std::uint8_t>(previewPlayerSlot),
                                         savedAppearance, savedAge) && savedAge == applyAge) {
            previewAppearance = savedAppearance;
        }
        previewAgeIndex = currentAgeIndex;
        previousPreviewPlayerSlot = previewPlayerSlot;
    }
    ImGui::Text("Target: %s | current Link age: %s",
                kPlayerSlots[previewPlayerSlot],
                applyAge == party::CharacterAge::Adult ? "Adult" : "Child");

    ImGui::Spacing();
    ImGui::Text("Donor bounds: %s", selectedLimb.vertexBoundsComplete ? "complete" : "partial/unavailable");
    if (selectedLimb.vertexBounds.IsValid()) {
        ImGui::Text("Donor vertices: %zu", selectedLimb.vertexBounds.vertexCount);
        ImGui::DragFloat3("Source anchor##O4TSourceAnchor", sourceAnchor.data(), 0.5F);
    }

    ImGui::TextWrapped("Target bounds (Link limb-local coordinates)");
    ImGui::DragFloat3("Target minimum##O4TTargetMin", targetMinimum.data(), 0.5F);
    ImGui::DragFloat3("Target maximum##O4TTargetMax", targetMaximum.data(), 0.5F);
    if (ImGui::Button("Set target anchor to bounds center##O4TCenterAnchor")) {
        for (std::size_t axis = 0U; axis < 3U; ++axis) {
            targetAnchor[axis] = (targetMinimum[axis] + targetMaximum[axis]) * 0.5F;
        }
    }
    ImGui::DragFloat3("Target anchor##O4TTargetAnchor", targetAnchor.data(), 0.5F);
    ImGui::DragFloat3("Rotation correction (degrees)##O4TRotation", rotationDegrees.data(), 1.0F);

    const party::CharacterBounds targetBounds{
        {targetMinimum[0], targetMinimum[1], targetMinimum[2]},
        {targetMaximum[0], targetMaximum[1], targetMaximum[2]},
    };
    const party::Vec3 sourceAnchorValue{sourceAnchor[0], sourceAnchor[1], sourceAnchor[2]};
    const party::Vec3 targetAnchorValue{targetAnchor[0], targetAnchor[1], targetAnchor[2]};
    constexpr float kDegreesToRadians = 0.01745329251994329577F;
    const party::Vec3 rotationRadians{
        rotationDegrees[0] * kDegreesToRadians,
        rotationDegrees[1] * kDegreesToRadians,
        rotationDegrees[2] * kDegreesToRadians,
    };

    const std::uint8_t ageMask = ageMaskIndex == 0
                                     ? party::kCharacterSupportsChild
                                     : (ageMaskIndex == 1
                                            ? party::kCharacterSupportsAdult
                                            : static_cast<std::uint8_t>(
                                                  party::kCharacterSupportsChild |
                                                  party::kCharacterSupportsAdult));
    const bool applyAgeSupported =
        (ageMask & (applyAge == party::CharacterAge::Child
                        ? party::kCharacterSupportsChild
                        : party::kCharacterSupportsAdult)) != 0U;

    if (!hasDraft) {
        if (ImGui::Button("Create first mesh fragment##O4TCreateDraft")) {
            party::CharacterPartDefinition candidate{};
            const bool built = BuildCharacterPartDefinitionFromLimb(
                sourceSkeleton, selectedLimb, nextPartId,
                static_cast<party::CharacterPartSlot>(slotIndex), displayName,
                static_cast<party::CharacterAttachmentPoint>(attachmentIndex),
                targetBounds, sourceAnchorValue, targetAnchorValue,
                rotationRadians, ageMask, candidate);
            if (built) {
                draft = std::move(candidate);
                hasDraft = true;
                statusMessage = "Draft created. Select other source skeletons/limbs to append more fragments.";
            } else {
                statusMessage = "Could not create this fragment. Check full donor bounds, target bounds, anchors and slot.";
            }
        }
    } else {
        ImGui::Text("Draft: %s | ID %u | %zu fragments",
                    draft.displayName.c_str(), static_cast<unsigned>(draft.id), draft.meshes.size());
        if (ImGui::Button("Append selected donor limb##O4TAppendDraft")) {
            if (AppendCharacterAssetLimbToPart(
                    sourceSkeleton, selectedLimb,
                    static_cast<party::CharacterAttachmentPoint>(attachmentIndex),
                    targetBounds, sourceAnchorValue, targetAnchorValue,
                    rotationRadians, draft)) {
                statusMessage = "Fragment appended. You can switch source skeletons and append another mesh.";
            } else {
                statusMessage = "Append rejected. The limb must be rigid, completely bounded and fit the target.";
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Discard draft##O4TDiscardDraft")) {
            draft = {};
            hasDraft = false;
            statusMessage = "Draft discarded.";
        }
        const bool allowedAge = applyAgeSupported;
        if (!allowedAge) {
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f),
                               "The selected appearance age is not supported by this part.");
        }
        if (allowedAge && ImGui::Button("Register and apply to selected player##O4TRegisterDraft")) {
            const std::uint16_t registeredId = draft.id;
            const party::CharacterPartSlot registeredSlot = draft.slot;
            const std::uint8_t targetPlayerSlot = static_cast<std::uint8_t>(previewPlayerSlot);
            if (RegisterCharacterPartDefinition(draft)) {
                party::CharacterAppearance updatedAppearance = previewAppearance;
                updatedAppearance.partIds[static_cast<std::size_t>(registeredSlot)] = registeredId;
                bool applied = SetPlayerCharacterAppearance(targetPlayerSlot, updatedAppearance, applyAge);
                if (applied) {
                    previewAppearance = updatedAppearance;
                } else {
                    // Preserve the new part even if another selected slot is
                    // incompatible with the selected player's current profile.
                    party::CharacterAppearance singlePartAppearance{};
                    singlePartAppearance.partIds[static_cast<std::size_t>(registeredSlot)] = registeredId;
                    applied = SetPlayerCharacterAppearance(targetPlayerSlot, singlePartAppearance, applyAge);
                    if (applied) {
                        previewAppearance = singlePartAppearance;
                    }
                }

                const bool persisted = SaveCharacterModelCustomizations();
                const std::string targetPlayerName =
                    "Player " + std::to_string(static_cast<unsigned>(targetPlayerSlot) + 1U);
                if (applied) {
                    statusMessage = persisted
                        ? "Registered, applied to " + targetPlayerName + " and saved to Shipwright user data."
                        : "Applied to " + targetPlayerName + " for this session, but the customization file could not be saved.";
                    CVarSetInteger(CVAR_PARTY_PARTS_ENABLED, 1);
                    SaveSettings();
                } else {
                    statusMessage = persisted
                        ? "The part definition was saved, but it cannot be applied to " + targetPlayerName + " at the current age."
                        : "Registered for this session, but it could not be applied or saved.";
                }
                ++nextPartId;
                draft = {};
                hasDraft = false;
            } else {
                statusMessage = "Registration failed. The part ID may already exist or one fragment is invalid.";
            }
        }
    }

    if (!statusMessage.empty()) {
        ImGui::TextWrapped("%s", statusMessage.c_str());
    }
}

void DrawCharacterModelExplorer() {
    ImGui::Spacing();
    ImGui::SeparatorText("3D model asset explorer");
    ImGui::TextWrapped(
        "Scan articulated models and static display-list resources, measure resolvable vertex bounds, and build "
        "calibrated donor parts. Only registered parts are passed to the experimental Link limb renderer.");

    if (ImGui::Button("Scan available character models##O4TAssetScan")) {
        ScanCharacterAssetLibrary();
    }

    const CharacterAssetScanResult& scan = GetCharacterAssetScanResult();
    if (!scan.scanned) {
        ImGui::TextDisabled("No scan has been run yet.");
        return;
    }

    ImGui::Text("%zu resources inspected; %zu skeletons; %zu static meshes; %zu rejected skeletons.",
                scan.examinedResourceCount, scan.skeletons.size(),
                scan.staticMeshes.size(), scan.rejectedSkeletonCount);
    if (scan.truncated) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f),
                           "The result reached the configured candidate cap.");
    }
    ImGui::TextWrapped("%s", scan.statusMessage.c_str());
    if (scan.boundsBudgetExhausted) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f),
                           "Some geometry bounds were skipped after the scan safety budget was reached.");
    }

    ImGui::SeparatorText("Articulated skeletons");
    if (scan.skeletons.empty()) {
        ImGui::TextDisabled("No compatible skeletons found.");
    } else {
        static int selectedSkeletonIndex = 0;
        static int selectedLimbIndex = 0;
        selectedSkeletonIndex = std::clamp(
            selectedSkeletonIndex, 0, static_cast<int>(scan.skeletons.size()) - 1);

        const CharacterAssetSkeleton& selectedSkeleton =
            scan.skeletons[static_cast<std::size_t>(selectedSkeletonIndex)];
        if (ImGui::BeginCombo("Source skeleton##O4TSourceSkeleton",
                              selectedSkeleton.displayName.c_str())) {
            for (int index = 0; index < static_cast<int>(scan.skeletons.size()); ++index) {
                const bool selected = selectedSkeletonIndex == index;
                const std::string label =
                    scan.skeletons[static_cast<std::size_t>(index)].displayName + "##O4TSkeleton" +
                    std::to_string(index);
                if (ImGui::Selectable(label.c_str(), selected)) {
                    selectedSkeletonIndex = index;
                }
                if (selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }

        const CharacterAssetSkeleton& skeleton =
            scan.skeletons[static_cast<std::size_t>(selectedSkeletonIndex)];
        selectedLimbIndex = skeleton.limbs.empty()
                                ? 0
                                : std::clamp(selectedLimbIndex, 0,
                                             static_cast<int>(skeleton.limbs.size()) - 1);
        ImGui::Text("Rig: %s | limbs: %u | rigid: %u | skinned: %u | specialized: %u",
                    GetCharacterAssetSkeletonKindName(skeleton.skeletonKind),
                    static_cast<unsigned>(skeleton.limbCount),
                    static_cast<unsigned>(skeleton.drawableLimbCount),
                    static_cast<unsigned>(skeleton.skinnedLimbCount),
                    static_cast<unsigned>(skeleton.specializedLimbCount));
        ImGui::TextWrapped("Resource: %s", skeleton.resourcePath.c_str());

        if (ImGui::BeginChild("O4TCharacterAssetLimbs", ImVec2(0.0f, 180.0f), true)) {
            for (std::size_t limbIndex = 0U; limbIndex < skeleton.limbs.size(); ++limbIndex) {
                const CharacterAssetLimb& limb = skeleton.limbs[limbIndex];
                const char* meshStatus = !limb.hasDisplayList
                                             ? "no mesh"
                                             : (limb.requiresSpecializedRenderer
                                                    ? "specialized renderer required"
                                                    : "rigid mesh available");
                const std::string limbLabel =
                    "Hook limb " + std::to_string(limb.hookLimbIndex) + " | " +
                    GetCharacterAssetLimbKindName(limb.kind) + " | " + meshStatus +
                    "##O4TLimb" + std::to_string(limbIndex);
                if (ImGui::Selectable(limbLabel.c_str(),
                                      selectedLimbIndex == static_cast<int>(limbIndex))) {
                    selectedLimbIndex = static_cast<int>(limbIndex);
                }
                ImGui::TextDisabled("Limb resource: %s", limb.resourcePath.c_str());
                if (!limb.primaryDisplayListPath.empty()) {
                    ImGui::TextDisabled("Mesh: %s", limb.primaryDisplayListPath.c_str());
                }
                if (!limb.secondaryDisplayListPath.empty()) {
                    ImGui::TextDisabled("Secondary mesh: %s", limb.secondaryDisplayListPath.c_str());
                }
                if (limb.vertexBounds.IsValid()) {
                    const auto& bounds = limb.vertexBounds;
                    ImGui::TextDisabled(
                        "Bounds %s | %zu vertices | X %.1f..%.1f Y %.1f..%.1f Z %.1f..%.1f",
                        limb.vertexBoundsComplete ? "complete" : "partial", bounds.vertexCount,
                        bounds.minimum.x, bounds.maximum.x, bounds.minimum.y, bounds.maximum.y,
                        bounds.minimum.z, bounds.maximum.z);
                } else if (limb.hasDisplayList) {
                    ImGui::TextDisabled("Vertex bounds unavailable or not safely resolvable.");
                }
            }
        }
        ImGui::EndChild();
        ImGui::TextWrapped(
            "Only Standard and LOD display-list limbs with complete bounds can be registered as rigid donors. "
            "Curve and skinned limbs need their own deformation or hierarchy adapter.");
        DrawCharacterPartCalibration(scan, skeleton, selectedLimbIndex);
    }

    ImGui::SeparatorText("Display-list resources (unclassified)");
    if (scan.staticMeshes.empty()) {
        ImGui::TextDisabled("No static display-list resources found.");
    } else {
        static int selectedStaticMeshIndex = 0;
        selectedStaticMeshIndex = std::clamp(
            selectedStaticMeshIndex, 0, static_cast<int>(scan.staticMeshes.size()) - 1);

        const CharacterAssetStaticMesh& selectedStaticMesh =
            scan.staticMeshes[static_cast<std::size_t>(selectedStaticMeshIndex)];
        if (ImGui::BeginCombo("Static mesh##O4TStaticMesh",
                              selectedStaticMesh.displayName.c_str())) {
            for (int index = 0; index < static_cast<int>(scan.staticMeshes.size()); ++index) {
                const bool selected = selectedStaticMeshIndex == index;
                const std::string label =
                    scan.staticMeshes[static_cast<std::size_t>(index)].displayName + "##O4TStaticMesh" +
                    std::to_string(index);
                if (ImGui::Selectable(label.c_str(), selected)) {
                    selectedStaticMeshIndex = index;
                }
                if (selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }

        const CharacterAssetStaticMesh& mesh =
            scan.staticMeshes[static_cast<std::size_t>(selectedStaticMeshIndex)];
        ImGui::Text("Object folder: %s", mesh.objectFolder.c_str());
        ImGui::Text("Display-list commands: %zu", mesh.instructionCount);
        ImGui::Text("Custom asset: %s", mesh.isCustomAsset ? "yes" : "no");
        ImGui::Text("Referenced by skeleton: %s",
                    mesh.referencedBySkeleton ? "yes (rig member)" : "no (loose resource)");
        if (mesh.vertexBounds.IsValid()) {
            const auto& bounds = mesh.vertexBounds;
            ImGui::Text(
                "Bounds %s | %zu vertices | X %.1f..%.1f Y %.1f..%.1f Z %.1f..%.1f",
                mesh.vertexBoundsComplete ? "complete" : "partial", bounds.vertexCount,
                bounds.minimum.x, bounds.maximum.x, bounds.minimum.y, bounds.maximum.y,
                bounds.minimum.z, bounds.maximum.z);
        } else {
            ImGui::TextDisabled("Vertex bounds unavailable or not safely resolvable.");
        }
        ImGui::TextWrapped("Resource: %s", mesh.resourcePath.c_str());
        ImGui::TextWrapped(
            "A display list may belong to a skeleton, scenery object or visual effect; finding it does not prove it is "
            "a character part. The bounds above are measured from resolvable OTR vertex loads; legacy segmented "
            "references may be incomplete. Inspect geometry, orientation and attachment point before classifying it.");
    }
}

void DrawOcarina4TimeMenu(WidgetInfo&) {
    using namespace UIWidgets;

    ImGui::TextWrapped("Local multiplayer for up to four players. Each additional player needs a separate controller.");
    ImGui::SeparatorText("Local Multiplayer");

    const bool localToggleChanged =
        CVarCheckbox("Enable multiplayer##O4TLocal", CVAR_PARTY_ENABLED,
                     CheckboxOptions().DefaultValue(false).Color(THEME_COLOR)
                         .Tooltip("Enables the Ocarina 4 Time runtime. Required for both local and online sessions."));
    bool localEnabled = CVarGetInteger(CVAR_PARTY_ENABLED, 0) != 0;

    static const char* displayModes[] = { "Split screen", "Single shared screen" };
    int displayMode = std::clamp(CVarGetInteger(CVAR_PARTY_DISPLAY_MODE, 0), 0, 1);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    if (ImGui::Combo("Display mode##O4TDisplayMode", &displayMode, displayModes,
                     2)) {
        CVarSetInteger(CVAR_PARTY_DISPLAY_MODE, displayMode);
        SaveSettings();
    }
    ImGui::TextWrapped("Split screen gives each player an independent view. Single shared screen uses one shared view; final camera and viewport presentation still needs in-game validation.");

    ImGui::TextWrapped("Character tunics are edited inside the game. Open the pause screen and press C-Down to show or hide the Ocarina 4 Time appearance panel.");
    const bool modularPartsChanged =
        CVarCheckbox("Enable experimental modular character parts##O4TModularParts",
                     CVAR_PARTY_PARTS_ENABLED,
                     CheckboxOptions().DefaultValue(false).Color(THEME_COLOR)
                         .Tooltip("Applies registered, calibrated donor meshes to locally controlled player models. Disabled by default."));
    if (modularPartsChanged) {
        SaveSettings();
    }
    ImGui::TextWrapped(
        "Modular model parts are experimental. The renderer supports all four local player slots, including "
        "secondary coop avatars. Remote online avatars are excluded until modular appearance data is synchronized.");
    if (CVarGetInteger(CVAR_PARTY_DEVELOPER_TOOLS, 0) != 0) {
        DrawCharacterModelExplorer();
    }

    ImGui::Spacing();
    ImGui::SeparatorText("Online Multiplayer (Experimental)");

    CVarCheckbox("Enable online session##O4TOnline", CVAR_PARTY_ONLINE_ENABLED,
                 CheckboxOptions().DefaultValue(false).Color(THEME_COLOR)
                     .Tooltip("Connects one game instance to an Anchor room. Online play is experimental."));
    bool onlineEnabled = CVarGetInteger(CVAR_PARTY_ONLINE_ENABLED, 0) != 0;
    if (localToggleChanged && !localEnabled && onlineEnabled) {
        CVarSetInteger(CVAR_PARTY_ONLINE_ENABLED, 0);
        SaveSettings();
        onlineEnabled = false;
    } else if (onlineEnabled && !localEnabled) {
        // Online uses the same runtime and Link actor adapter; enabling it also
        // activates the multiplayer runtime rather than leaving a dead relay CVar.
        CVarSetInteger(CVAR_PARTY_ENABLED, 1);
        SaveSettings();
        localEnabled = true;
    }

    ImGui::Text("Anchor server");
    CVarInputString("Host##O4THost", CVAR_PARTY_ONLINE_HOST,
                    InputOptions().Color(THEME_COLOR).DefaultValue("anchor.hm64.org")
                        .PlaceholderText("anchor.hm64.org").Size(ImVec2(-1.0f, 0.0f)));
    CVarInputInt("Port##O4TPort", CVAR_PARTY_ONLINE_PORT,
                 InputOptions().Color(THEME_COLOR).DefaultValue("43383")
                     .Size(ImVec2(ImGui::GetFontSize() * 8.0f, 0.0f)));
    CVarInputString("Player name##O4TPlayerName", CVAR_PARTY_ONLINE_PLAYER_NAME,
                    InputOptions().Color(THEME_COLOR).DefaultValue("Player")
                        .PlaceholderText("Player").Size(ImVec2(-1.0f, 0.0f)));
    ImGui::Text("Room code");
    CVarInputString("##O4TRoomCode", CVAR_PARTY_ONLINE_ROOM_CODE,
                    InputOptions().Color(THEME_COLOR).DefaultValue("")
                        .PlaceholderText("4 to 32 letters, numbers, - or _")
                        .Size(ImVec2(-1.0f, 0.0f)));

    onlineEnabled = CVarGetInteger(CVAR_PARTY_ONLINE_ENABLED, 0) != 0;
    const std::string roomCode = CVarGetString(CVAR_PARTY_ONLINE_ROOM_CODE, "");
    const std::string host = CVarGetString(CVAR_PARTY_ONLINE_HOST, "anchor.hm64.org");
    const int configuredPort = CVarGetInteger(CVAR_PARTY_ONLINE_PORT, 43383);
    if (onlineEnabled && !IsValidRoomCode(roomCode)) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f),
                           "Room code must contain 4 to 32 letters, numbers, - or _.");
    }
    if (onlineEnabled && host.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "Enter a server host.");
    }
    if (onlineEnabled && (configuredPort < 1 || configuredPort > 65535)) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "Server port must be between 1 and 65535.");
    }

    const bool validOnlineConfiguration =
        IsValidRoomCode(roomCode) && !host.empty() && configuredPort >= 1 && configuredPort <= 65535;

    ImGui::Spacing();
    ImGui::SeparatorText("Connection status");
    if (!onlineEnabled) {
        ImGui::TextDisabled("Offline");
    } else if (!validOnlineConfiguration) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "Configuration incomplete.");
    } else if (IsOnlineCapacityRejected()) {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.25f, 1.0f),
                           "Room is full: this client is outside the active four-player roster.");
    } else if (!IsOnlineConnected()) {
        ImGui::Text("Connecting to Anchor...");
    } else if (!IsOnlineReady()) {
        ImGui::Text("Connected; waiting for room assignment...");
    } else {
        ImGui::TextColored(ImVec4(0.35f, 0.9f, 0.45f, 1.0f),
                           "Connected - %u/4 participants (peer ID: %u)",
                           static_cast<unsigned>(GetOnlineParticipantCount()),
                           static_cast<unsigned>(GetOnlinePeerId()));
    }

    const std::string serverMessage = GetOnlineStatusMessage();
    if (!serverMessage.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "Anchor: %s", serverMessage.c_str());
    }

    if (onlineEnabled && IsOnlineReady() && !IsOnlineCapacityRejected()) {
        ImGui::Spacing();
        ImGui::SeparatorText("Participants");
        for (std::uint8_t playerId = 0U; playerId < 4U; ++playerId) {
            const std::uint32_t peerId = GetOnlinePlayerPeerId(playerId);
            if (peerId == 0U) {
                continue;
            }
            const std::string participantName = GetOnlinePlayerName(playerId);
            const char* localLabel = playerId == 0U ? " (you)" : "";
            ImGui::BulletText("Player %u%s: %s  [ID: %u]",
                              static_cast<unsigned>(playerId) + 1U, localLabel,
                              participantName.empty() ? "Unknown" : participantName.c_str(),
                              static_cast<unsigned>(peerId));
        }
    }

    ImGui::TextWrapped("Online sessions currently support one Link per game instance and up to four peers per room. The participant list shows the active roster. Scene transitions, remote interactions and camera presentation are not yet validated between real game clients.");
}

void RegisterOcarina4TimeMenu() {
    const auto menu = SohGui::GetSohMenu();
    if (menu == nullptr) {
        return;
    }

    WidgetPath path = { "Network", "Ocarina 4 Time", SECTION_COLUMN_1 };
    menu->AddSidebarEntry("Network", path.sidebarName, 1U);
    menu->AddWidget(path, "Ocarina 4 Time Settings", WIDGET_CUSTOM)
        .CustomFunction(DrawOcarina4TimeMenu)
        .HideInSearch(true);
}

static RegisterMenuInitFunc sOcarina4TimeMenuInit(RegisterOcarina4TimeMenu);

} // namespace
} // namespace Ocarina4Time
