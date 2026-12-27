#pragma once

#include "party/CharacterCustomization.hpp"

#include <cstdint>

namespace Ocarina4Time {

// Registers a validated modular part for the in-game Link renderer.
bool RegisterCharacterPartDefinition(party::CharacterPartDefinition definition);

// Player 0 is the native Link actor. Slots 1-3 are reserved for future
// adapters for local coop avatars, which use a separate draw path today.
bool SetPlayerCharacterAppearance(std::uint8_t playerSlot,
                                 const party::CharacterAppearance& appearance,
                                 party::CharacterAge age);

// Writes the current catalog and valid player appearances to Shipwright user data.
bool SaveCharacterModelCustomizations();

// Returns false without modifying outputs when the slot has no valid profile.
bool GetPlayerCharacterAppearance(std::uint8_t playerSlot,
                                  party::CharacterAppearance& appearance,
                                  party::CharacterAge& age);

void ClearCharacterModelCustomizations();

} // namespace Ocarina4Time
