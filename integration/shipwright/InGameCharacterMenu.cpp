#include "InGameCharacterMenu.hpp"

#include "libu64/gfxprint.h"
#include "functions.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/window/Window.h>

#include <algorithm>
#include <array>
#include <cstdint>

extern "C" {
#include "macros.h"
#include "variables.h"
#include "functions.h"
extern PlayState* gPlayState;
}

namespace Ocarina4Time {
namespace {

#define CVAR_PARTY_CUSTOMIZATION_ENABLED CVAR_ENHANCEMENT("Ocarina4TimeCustomizationEnabled")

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

bool sMenuOpen = false;
std::uint8_t sSelectedPlayer = 0U;

bool IsPauseMenuReady(const PlayState* play) {
    return play != nullptr && play->pauseCtx.state == 6 && play->pauseCtx.debugState == 0;
}

void SaveSettings() {
    Ship::Context* context = Ship::Context::GetRawInstance();
    if (context == nullptr || context->GetWindow() == nullptr ||
        context->GetWindow()->GetGui() == nullptr) {
        return;
    }
    context->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
}

void ChangeSelectedTunic(int direction) {
    if (sSelectedPlayer >= kTunicCVars.size() || direction == 0) {
        return;
    }

    const char* cvar = kTunicCVars[sSelectedPlayer];
    const int current = std::clamp(CVarGetInteger(cvar, -1), -1, 2);
    const int next = ((current + 1 + direction + 4) % 4) - 1;
    CVarSetInteger(CVAR_PARTY_CUSTOMIZATION_ENABLED, 1);
    CVarSetInteger(cvar, next);
    SaveSettings();
}

int GetSelectedTunic() {
    if (sSelectedPlayer >= kTunicCVars.size()) {
        return -1;
    }
    return std::clamp(CVarGetInteger(kTunicCVars[sSelectedPlayer], -1), -1, 2);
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
        return;
    }

    if (!sMenuOpen) {
        return;
    }

    if ((pressed & BTN_CUP) != 0U) {
        sSelectedPlayer = static_cast<std::uint8_t>((sSelectedPlayer + 1U) % 4U);
    }

    if ((pressed & BTN_CLEFT) != 0U) {
        ChangeSelectedTunic(-1);
    } else if ((pressed & BTN_CRIGHT) != 0U) {
        ChangeSelectedTunic(1);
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

    OPEN_DISPS(gfxCtx);

    // Match the translucent overlay technique used by Shipwright's own
    // Kaleidoscope debug panel, keeping the pause page visible behind it.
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
    GfxPrint_Printf(&printer, "TUNIC STYLE");

    GfxPrint_SetColor(&printer, 145, 224, 166, 255);
    GfxPrint_SetPos(&printer, 8, 16);
    GfxPrint_Printf(&printer, "< %s >",
                    kTunicNames[static_cast<std::size_t>(GetSelectedTunic() + 1)]);

    GfxPrint_SetColor(&printer, 194, 195, 203, 255);
    GfxPrint_SetPos(&printer, 8, 19);
    GfxPrint_Printf("C-DOWN: OPEN / CLOSE");
    if (play->pauseCtx.pageIndex == PAUSE_QUEST) {
        GfxPrint_SetPos(&printer, 8, 21);
        GfxPrint_Printf("C-UP / LEFT / RIGHT: QUESTS");
    } else {
        GfxPrint_SetPos(&printer, 8, 21);
        GfxPrint_Printf("C-UP: NEXT PLAYER");
        GfxPrint_SetPos(&printer, 8, 23);
        GfxPrint_Printf("C-LEFT / RIGHT: TUNIC");
    }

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
}

} // namespace Ocarina4Time
