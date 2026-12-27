#pragma once

#include "party/PartyRuntime.hpp"

struct PlayState;

namespace Ocarina4Time {

// Call once per gameplay frame after PartyRuntime::Tick() has produced the
// current contexts. Player 0 remains the original Shipwright Link actor.
void CoopAvatarActor_Sync(PlayState* play, party::PartyRuntime& runtime);

} // namespace Ocarina4Time
