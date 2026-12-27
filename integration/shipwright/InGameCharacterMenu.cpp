#include "InGameCharacterMenu.hpp"

#include "libu64/gfxprint.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/window/Window.h>

#include <algorithm>
#include <array>
#include <cstdint>

extern "C" {
#include "variables.h"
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

    Gfx* polyOpa = POLY_OPA_DISP;
    Gfx* gfx = Graph_GfxPlusOne(polyOpa);
    gSPDisplayList(OVERLAY_DISP++, gfx);

    GfxPrint printer;
    GfxPrint_Init(&printer);
    GfxPrint_Open(&printer, gfx);

    GfxPrint_SetColor(&printer, 255, 205, 105, 255);
    GfxPrint_SetPos(&printer, 4, 5);
    GfxPrint_Printf(&printer, "OCARINA 4 TIME");

    GfxPrint_SetColor(&printer, 235, 225, 195, 255);
    GfxPrint_SetPos(&printer, 4, 7);
    GfxPrint_Printf(&printer, "APPEARANCE");

    GfxPrint_SetColor(&printer, 255, 205, 105, 255);
    GfxPrint_SetPos(&printer, 4, 11);
    GfxPrint_Printf(&printer, "PLAYER %u / 4",
                    static_cast<unsigned>(sSelectedPlayer) + 1U);

    GfxPrint_SetColor(&printer, 235, 225, 195, 255);
    GfxPrint_SetPos(&printer, 4, 14);
    GfxPrint_Printf(&printer, "TUNIC");

    GfxPrint_SetColor(&printer, 135, 220, 150, 255);
    GfxPrint_SetPos(&printer, 4, 16);
    GfxPrint_Printf(&printer, "< %s >", kTunicNames[static_cast<std::size_t>(GetSelectedTunic() + 1)]);

    GfxPrint_SetColor(&printer, 195, 195, 185, 255);
    GfxPrint_SetPos(&printer, 4, 20);
    GfxPrint_Printf("C-DOWN: OPEN / CLOSE");
    if (play->pauseCtx.pageIndex == PAUSE_QUEST) {
        GfxPrint_SetPos(&printer, 4, 22);
        GfxPrint_Printf("CHANGE PAUSE PAGE TO EDIT");
    } else {
        GfxPrint_SetPos(&printer, 4, 22);
        GfxPrint_Printf("C-UP: NEXT PLAYER");
        GfxPrint_SetPos(&printer, 4, 24);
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
