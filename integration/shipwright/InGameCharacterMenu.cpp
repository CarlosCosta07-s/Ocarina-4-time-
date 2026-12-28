#include "InGameCharacterMenu.hpp"

#include "CharacterModelRenderer.hpp"
#include "libu64/gfxprint.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/window/Window.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

extern "C" {
#include "macros.h"
#include "variables.h"
#include "functions.h"
}

namespace Ocarina4Time {
namespace {

#define CVAR_PARTY_CUSTOMIZATION_ENABLED CVAR_ENHANCEMENT("Ocarina4TimeCustomizationEnabled")
#define CVAR_PARTY_PARTS_ENABLED CVAR_ENHANCEMENT("Ocarina4TimePartsEnabled")

constexpr std::array<const char*, 4> kTunicCVars = {
    CVAR_ENHANCEMENT("Ocarina4TimePlayer1Tunic"),
    CVAR_ENHANCEMENT("Ocarina4TimePlayer2Tunic"),
    CVAR_ENHANCEMENT("Ocarina4TimePlayer3Tunic"),
    CVAR_ENHANCEMENT("Ocarina4TimePlayer4Tunic"),
};

constexpr std::array<const char*, 4> kTunicNames = {
    "Use equipped tunic",
    "Kokiri Green",
    "Goron Red",
    "Zora Blue",
};

constexpr std::array<const char*, party::kCharacterPartSlotCount + 1U> kAppearanceCategories = {
    "Tunic",
    "Head",
    "Hair",
    "Face",
    "Headgear",
    "Torso",
    "Waist",
    "Left shoulder",
    "Right shoulder",
    "Left arm",
    "Right arm",
    "Left hand",
    "Right hand",
    "Left leg",
    "Right leg",
    "Left foot",
    "Right foot",
    "Back accessory",
    "Front accessory",
};

bool sMenuOpen = false;
std::uint8_t sSelectedPlayer = 0U;
// Category zero is the existing tunic selector; the remaining entries map to
// CharacterPartSlot values in their enum order.
std::size_t sSelectedCategory = 0U;
std::string sFeedback{};
bool sFeedbackSuccess = true;

bool IsPauseMenuReady(const PlayState* play) {
    return play != nullptr && play->pauseCtx.state == 6 && play->pauseCtx.debugState == 0;
}

party::CharacterAge GetCurrentLinkAge() {
    return gSaveContext.linkAge == LINK_AGE_ADULT ? party::CharacterAge::Adult
                                                  : party::CharacterAge::Child;
}

void SaveSettings() {
    Ship::Context* context = Ship::Context::GetRawInstance();
    if (context == nullptr || context->GetWindow() == nullptr ||
        context->GetWindow()->GetGui() == nullptr) {
        return;
    }
    context->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
}

void ChangeSelectedCategory(int direction) {
    if (direction == 0) {
        return;
    }
    const int count = static_cast<int>(kAppearanceCategories.size());
    const int current = static_cast<int>(sSelectedCategory);
    sSelectedCategory = static_cast<std::size_t>((current + direction + count) % count);
    sFeedback.clear();
}

int GetSelectedTunic() {
    if (sSelectedPlayer >= kTunicCVars.size()) {
        return -1;
    }
    return std::clamp(CVarGetInteger(kTunicCVars[sSelectedPlayer], -1), -1, 2);
}

bool IsPartIdAvailable(const std::vector<CharacterPartMenuOption>& options, std::uint16_t id) {
    return std::any_of(options.begin(), options.end(),
                       [id](const CharacterPartMenuOption& option) { return option.id == id; });
}

void ChangeSelectedAppearance(int direction) {
    if (direction == 0 || sSelectedPlayer >= kTunicCVars.size()) {
        return;
    }

    if (sSelectedCategory == 0U) {
        const char* cvar = kTunicCVars[sSelectedPlayer];
        const int current = std::clamp(CVarGetInteger(cvar, -1), -1, 2);
        const int next = ((current + 1 + direction + 4) % 4) - 1;
        CVarSetInteger(CVAR_PARTY_CUSTOMIZATION_ENABLED, 1);
        CVarSetInteger(cvar, next);
        SaveSettings();
        sFeedback = "Tunic setting saved";
        sFeedbackSuccess = true;
        return;
    }

    const party::CharacterAge age = GetCurrentLinkAge();
    const auto partSlot = static_cast<party::CharacterPartSlot>(sSelectedCategory - 1U);
    const std::vector<CharacterPartMenuOption> options = GetCharacterPartOptions(partSlot, age);
    if (options.empty()) {
        sFeedback = "No compatible parts registered";
        sFeedbackSuccess = false;
        return;
    }

    party::CharacterAppearance appearance{};
    party::CharacterAge savedAge = age;
    if (GetPlayerCharacterAppearance(sSelectedPlayer, appearance, savedAge)) {
        // Preserve existing pieces that support the current age and clear only
        // incompatible IDs. This avoids a mixed child/adult assembly failing
        // when the player changes age.
        for (std::size_t index = 0U; index < party::kCharacterPartSlotCount; ++index) {
            const std::uint16_t selectedId = appearance.partIds[index];
            if (selectedId == party::kNoCharacterPart) {
                continue;
            }
            const auto existingSlot = static_cast<party::CharacterPartSlot>(index);
            if (!IsPartIdAvailable(GetCharacterPartOptions(existingSlot, age), selectedId)) {
                appearance.partIds[index] = party::kNoCharacterPart;
            }
        }
    }

    const std::size_t slotIndex = static_cast<std::size_t>(partSlot);
    std::size_t currentOptionIndex = 0U; // zero is the unmodified Link mesh.
    for (std::size_t index = 0U; index < options.size(); ++index) {
        if (options[index].id == appearance.partIds[slotIndex]) {
            currentOptionIndex = index + 1U;
            break;
        }
    }

    const int optionCount = static_cast<int>(options.size() + 1U);
    const int nextOptionIndex =
        (static_cast<int>(currentOptionIndex) + direction + optionCount) % optionCount;
    appearance.partIds[slotIndex] =
        nextOptionIndex == 0 ? party::kNoCharacterPart
                             : options[static_cast<std::size_t>(nextOptionIndex - 1)].id;

    if (!SetPlayerCharacterAppearance(sSelectedPlayer, appearance, age)) {
        sFeedback = "Could not apply this appearance";
        sFeedbackSuccess = false;
        return;
    }

    CVarSetInteger(CVAR_PARTY_PARTS_ENABLED, 1);
    const bool saved = SaveCharacterModelCustomizations();
    SaveSettings();
    sFeedback = saved ? "Appearance saved" : "Applied for this session only";
    sFeedbackSuccess = saved;
}

std::string GetSelectedAppearanceValue() {
    if (sSelectedCategory == 0U) {
        return kTunicNames[static_cast<std::size_t>(GetSelectedTunic() + 1)];
    }

    party::CharacterAppearance appearance{};
    party::CharacterAge savedAge = GetCurrentLinkAge();
    if (!GetPlayerCharacterAppearance(sSelectedPlayer, appearance, savedAge)) {
        return "None (base Link mesh)";
    }
    if (savedAge != GetCurrentLinkAge()) {
        return "Choose a part to update this age";
    }

    const auto partSlot = static_cast<party::CharacterPartSlot>(sSelectedCategory - 1U);
    const std::uint16_t selectedId =
        appearance.partIds[static_cast<std::size_t>(partSlot)];
    if (selectedId == party::kNoCharacterPart) {
        return "None (base Link mesh)";
    }

    const auto options = GetCharacterPartOptions(partSlot, GetCurrentLinkAge());
    for (const CharacterPartMenuOption& option : options) {
        if (option.id == selectedId) {
            return option.displayName;
        }
    }
    return "Unavailable for this age";
}

} // namespace

void UpdateInGameCharacterMenu(PlayState* play) {
    if (!IsPauseMenuReady(play)) {
        sMenuOpen = false;
        return;
    }

    if (sMenuOpen && play->pauseCtx.pageIndex == PAUSE_QUEST) {
        sMenuOpen = false;
        return;
    }

    const std::uint16_t pressed = play->state.input[0].press.button;
    if ((pressed & BTN_CDOWN) != 0U && play->pauseCtx.pageIndex != PAUSE_QUEST) {
        sMenuOpen = !sMenuOpen;
        sFeedback.clear();
        return;
    }

    if (!sMenuOpen) {
        return;
    }

    // The Shipwright pause menu reserves L for its debug overlay and R for
    // page switching. Use C-Up + C-Left/Right as a modifier chord instead.
    // The quest page closes this overlay above, so its C-Up randomizer action
    // remains untouched.
    const bool categoryPrevious =
        (pressed & (BTN_CUP | BTN_CLEFT)) == (BTN_CUP | BTN_CLEFT);
    const bool categoryNext =
        (pressed & (BTN_CUP | BTN_CRIGHT)) == (BTN_CUP | BTN_CRIGHT);
    if (categoryPrevious || categoryNext) {
        ChangeSelectedCategory(categoryPrevious ? -1 : 1);
        return;
    }

    if ((pressed & BTN_CUP) != 0U) {
        sSelectedPlayer = static_cast<std::uint8_t>((sSelectedPlayer + 1U) % 4U);
        sFeedback.clear();
    }

    if ((pressed & BTN_CLEFT) != 0U) {
        ChangeSelectedAppearance(-1);
    } else if ((pressed & BTN_CRIGHT) != 0U) {
        ChangeSelectedAppearance(1);
    }
}

void DrawInGameCharacterMenu(PlayState* play) {
    if (!sMenuOpen || !IsPauseMenuReady(play)) {
        return;
    }

    GraphicsContext* gfxCtx = play->state.gfxCtx;
    if (gfxCtx == nullptr) {
        return;
    }

    const std::string value = GetSelectedAppearanceValue();
    const char* const category = kAppearanceCategories[sSelectedCategory];

    OPEN_DISPS(gfxCtx);

    // Keep the pause page visible under the in-game wardrobe overlay.
    Gfx_SetupDL_39Opa(gfxCtx);
    gDPSetRenderMode(POLY_OPA_DISP++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(POLY_OPA_DISP++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, 178, 132, 58, 235);
    gDPFillRectangle(POLY_OPA_DISP++, 43, 39, 277, 201);
    gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, 7, 10, 17, 232);
    gDPFillRectangle(POLY_OPA_DISP++, 46, 42, 274, 198);
    gDPPipeSync(POLY_OPA_DISP++);
    gDPSetCombineLERP(POLY_OPA_DISP++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0,
                      0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0);

    Gfx* polyOpa = POLY_OPA_DISP;
    Gfx* gfx = Graph_GfxPlusOne(polyOpa);
    gSPDisplayList(OVERLAY_DISP++, gfx);

    GfxPrint printer;
    GfxPrint_Init(&printer);
    GfxPrint_Open(&printer, gfx);

    GfxPrint_SetColor(&printer, 255, 211, 130, 255);
    GfxPrint_SetPos(&printer, 8, 7);
    GfxPrint_Printf(&printer, "OCARINA 4 TIME");

    GfxPrint_SetColor(&printer, 238, 230, 207, 255);
    GfxPrint_SetPos(&printer, 8, 9);
    GfxPrint_Printf(&printer, "CHARACTER APPEARANCE");

    GfxPrint_SetColor(&printer, 255, 211, 130, 255);
    GfxPrint_SetPos(&printer, 8, 12);
    GfxPrint_Printf(&printer, "PLAYER %u / 4",
                    static_cast<unsigned>(sSelectedPlayer) + 1U);

    GfxPrint_SetColor(&printer, 238, 230, 207, 255);
    GfxPrint_SetPos(&printer, 8, 14);
    GfxPrint_Printf(&printer, "CATEGORY: %s", category);

    GfxPrint_SetColor(&printer, 145, 224, 166, 255);
    GfxPrint_SetPos(&printer, 8, 16);
    GfxPrint_Printf(&printer, "< %.26s >", value.c_str());

    GfxPrint_SetColor(&printer, sFeedbackSuccess ? 145 : 255,
                      sFeedbackSuccess ? 224 : 174,
                      sFeedbackSuccess ? 166 : 92, 255);
    GfxPrint_SetPos(&printer, 8, 18);
    GfxPrint_Printf("%.28s", sFeedback.empty() ? " " : sFeedback.c_str());

    GfxPrint_SetColor(&printer, 194, 195, 203, 255);
    GfxPrint_SetPos(&printer, 8, 20);
    GfxPrint_Printf("C-UP: PLAYER");
    GfxPrint_SetPos(&printer, 8, 22);
    GfxPrint_Printf("C-UP + C-LEFT/RIGHT: CATEGORY");
    GfxPrint_SetPos(&printer, 8, 24);
    GfxPrint_Printf("C-LEFT / RIGHT: SELECT");
    GfxPrint_SetPos(&printer, 8, 24);
    GfxPrint_Printf("C-DOWN: CLOSE");

    gfx = GfxPrint_Close(&printer);
    GfxPrint_Destroy(&printer);

    gSPEndDisplayList(gfx++);
    Graph_BranchDlist(polyOpa, gfx);
    POLY_OPA_DISP = gfx;

    CLOSE_DISPS(gfxCtx);
}

void ResetInGameCharacterMenu() {
    sMenuOpen = false;
    sSelectedPlayer = 0U;
    sSelectedCategory = 0U;
    sFeedback.clear();
}

} // namespace Ocarina4Time
