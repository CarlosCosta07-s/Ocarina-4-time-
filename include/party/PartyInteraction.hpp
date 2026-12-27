#pragma once

#include "party/Types.hpp"

#include <vector>

namespace party {

struct InteractionRules {
    float grabRange = 1.75F;
    float grabVerticalRange = 1.25F;
    float carryOffsetY = 1.15F;
    float tossSpeed = 6.5F;
    float tossLift = 4.0F;
    float gravity = 13.0F;
    float floorY = 0.0F;
};

// Non-damaging party interaction. It changes movement only and has no health,
// weapon, damage, or injury model. Player IDs must be unique in the collection.
bool TryGrab(std::vector<PlayerState>& players, std::uint8_t carrierId, std::uint8_t targetId,
             const InteractionRules& rules = {});

bool TossCarried(std::vector<PlayerState>& players, std::uint8_t carrierId,
                 const InteractionRules& rules = {});

void UpdateInteractions(std::vector<PlayerState>& players, float deltaSeconds,
                        const InteractionRules& rules = {});

// Removes dangling carry links after a player disconnects or a target is removed.
void SanitizeInteractions(std::vector<PlayerState>& players);

// Keeps carried players attached to their carrier without simulating world physics.
void UpdateCarriedPlayers(std::vector<PlayerState>& players, float carryOffsetY,
                          float carryOffsetForward = 0.0F);

} // namespace party
