#pragma once

#include "party/PartyRuntime.hpp"

struct PlayState;

namespace Ocarina4Time {

// Call once per gameplay frame after PartyRuntime::Tick() has produced the
// current contexts. Player 0 remains the original Shipwright Link actor.
void CoopAvatarActor_Sync(PlayState* play, party::PartyRuntime& runtime);

// Applies carry/toss state to the original Link actor after its native update.
// Secondary avatars are handled by CoopAvatarActor_Update.
void CoopAvatarActor_UpdateMainPlayerInteraction(PlayState* play, party::PartyRuntime& runtime);
void CoopAvatarActor_ResetMainPlayerInteraction(PlayState* play);

} // namespace Ocarina4Time
