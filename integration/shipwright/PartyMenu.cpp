#include "PartyRuntimeBridge.hpp"
#include "CharacterAssetScanner.hpp"

#include "soh/ShipInit.hpp"
#include "soh/SohGui/MenuTypes.h"
#include "soh/SohGui/SohGui.hpp"
#include "soh/SohGui/SohMenu.h"
#include "soh/SohGui/UIWidgets.hpp"

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/window/Window.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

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
#define CVAR_PARTY_CUSTOMIZATION_ENABLED CVAR_ENHANCEMENT("Ocarina4TimeCustomizationEnabled")
#define CVAR_PARTY_PLAYER1_TUNIC CVAR_ENHANCEMENT("Ocarina4TimePlayer1Tunic")
#define CVAR_PARTY_PLAYER2_TUNIC CVAR_ENHANCEMENT("Ocarina4TimePlayer2Tunic")
#define CVAR_PARTY_PLAYER3_TUNIC CVAR_ENHANCEMENT("Ocarina4TimePlayer3Tunic")
#define CVAR_PARTY_PLAYER4_TUNIC CVAR_ENHANCEMENT("Ocarina4TimePlayer4Tunic")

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

void DrawCharacterCustomization() {
    using namespace UIWidgets;

    ImGui::Spacing();
    ImGui::SeparatorText("Character customization");
    CVarCheckbox("Enable appearance customization##O4TCustomization",
                 CVAR_PARTY_CUSTOMIZATION_ENABLED,
                 CheckboxOptions().DefaultValue(false).Color(THEME_COLOR)
                     .Tooltip("Changes the tunic appearance while the world is rendered; gameplay equipment remains unchanged."));

    static const char* tunicOptions[] = {
        "Use equipped tunic",
        "Kokiri Green",
        "Goron Red",
        "Zora Blue",
    };
    static const char* playerLabels[] = {
        "Player 1 (Link)",
        "Player 2",
        "Player 3",
        "Player 4",
    };
    const char* tunicCVars[] = {
        CVAR_PARTY_PLAYER1_TUNIC,
        CVAR_PARTY_PLAYER2_TUNIC,
        CVAR_PARTY_PLAYER3_TUNIC,
        CVAR_PARTY_PLAYER4_TUNIC,
    };

    for (std::size_t playerIndex = 0U; playerIndex < 4U; ++playerIndex) {
        int selectedOption = std::clamp(
            CVarGetInteger(tunicCVars[playerIndex], -1) + 1, 0, 3);
        const std::string label =
            std::string(playerLabels[playerIndex]) + " tunic##O4TTunic" +
            std::to_string(playerIndex + 1U);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        if (ImGui::Combo(label.c_str(), &selectedOption, tunicOptions, 4)) {
            CVarSetInteger(tunicCVars[playerIndex], selectedOption - 1);
            SaveSettings();
        }
    }

    ImGui::TextWrapped(
        "Each player slot has an independent appearance choice. The override is applied only during world rendering, "
        "so it does not change the real equipment, saved inventory, tunic protection or gameplay rules. "
        "Slots 2 to 4 take effect when those local players are active; online participants send their own appearance.");
}

void DrawCharacterModelExplorer() {
    ImGui::Spacing();
    ImGui::SeparatorText("3D model asset explorer");
    ImGui::TextWrapped(
        "Scan articulated models and static display-list resources available in the current game archive. "
        "This indexes source meshes; it does not replace Link's geometry yet.");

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

    ImGui::SeparatorText("Articulated skeletons");
    if (scan.skeletons.empty()) {
        ImGui::TextDisabled("No compatible skeletons found.");
    } else {
        static int selectedSkeletonIndex = 0;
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
        ImGui::Text("Rig: %s | limbs: %u | rigid: %u | skinned: %u | specialized: %u",
                    GetCharacterAssetSkeletonKindName(skeleton.skeletonKind),
                    static_cast<unsigned>(skeleton.limbCount),
                    static_cast<unsigned>(skeleton.drawableLimbCount),
                    static_cast<unsigned>(skeleton.skinnedLimbCount),
                    static_cast<unsigned>(skeleton.specializedLimbCount));
        ImGui::TextWrapped("Resource: %s", skeleton.resourcePath.c_str());

        if (ImGui::BeginChild("O4TCharacterAssetLimbs", ImVec2(0.0f, 180.0f), true)) {
            for (const CharacterAssetLimb& limb : skeleton.limbs) {
                const char* meshStatus = !limb.hasDisplayList
                                             ? "no mesh"
                                             : (limb.requiresSpecializedRenderer
                                                    ? "specialized renderer required"
                                                    : "rigid mesh available");
                ImGui::BulletText(
                    "Hook limb %u | %s | %s | joint (%d, %d, %d)",
                    static_cast<unsigned>(limb.hookLimbIndex),
                    GetCharacterAssetLimbKindName(limb.kind), meshStatus,
                    static_cast<int>(limb.jointX), static_cast<int>(limb.jointY),
                    static_cast<int>(limb.jointZ));
                ImGui::TextDisabled("Limb resource: %s", limb.resourcePath.c_str());
                if (!limb.primaryDisplayListPath.empty()) {
                    ImGui::TextDisabled("Mesh: %s", limb.primaryDisplayListPath.c_str());
                }
                if (!limb.secondaryDisplayListPath.empty()) {
                    ImGui::TextDisabled("Secondary mesh: %s", limb.secondaryDisplayListPath.c_str());
                }
            }
        }
        ImGui::EndChild();
        ImGui::TextWrapped(
            "Only Standard and LOD display-list limbs are immediate rigid donor candidates. Curve and skinned "
            "limbs need their own deformation or hierarchy adapter.");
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
        ImGui::TextWrapped("Resource: %s", mesh.resourcePath.c_str());
        ImGui::TextWrapped(
            "A display list may belong to a skeleton, scenery object or visual effect; finding it does not prove it is "
            "a character part. Consider it for rigid accessories or armor only after its geometry, bounds, orientation "
            "and attachment point have been inspected and calibrated.");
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

    DrawCharacterCustomization();
    DrawCharacterModelExplorer();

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
