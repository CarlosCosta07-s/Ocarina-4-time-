#pragma once

#include "party/PartyRuntime.hpp"

#include <array>
#include <cstdint>

struct PlayState;
struct Player;

namespace Ocarina4Time {

// Call once per gameplay frame after PartyRuntime::Tick() has produced the
// current contexts. Player 0 remains the original Shipwright Link actor.
void CoopAvatarActor_Sync(PlayState* play, party::PartyRuntime& runtime);

// Applies carry/toss state to the original Link actor after its native update.
// Secondary avatars are handled by CoopAvatarActor_Update.
void CoopAvatarActor_UpdateMainPlayerInteraction(PlayState* play, party::PartyRuntime& runtime);
void CoopAvatarActor_ResetMainPlayerInteraction(PlayState* play);

// Applies per-slot tunic overrides only between the world draw begin/end hooks.
// The original equipment value is restored before gameplay continues.
void CoopAvatarActor_BeginAppearanceDraw(
    PlayState* play, const std::array<std::int8_t, party::kMaxLocalPlayers>& tunicOverrides);
void CoopAvatarActor_EndAppearanceDraw(PlayState* play);
void CoopAvatarActor_ResetAppearanceDraw();

// Resolves a Player_Draw invocation to player slot and age. Remote online
// avatars are identified so local-only appearance data is never applied to them.
bool CoopAvatarActor_GetDrawInfo(PlayState* play, Player* player,
                                 std::uint8_t& playerSlot, bool& isRemote,
                                 std::int32_t& linkAge);

} // namespace Ocarina4Time
