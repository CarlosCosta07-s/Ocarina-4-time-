#pragma once

#include "party/CharacterCustomization.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace Ocarina4Time {

struct CharacterPartMenuOption {
    std::uint16_t id = party::kNoCharacterPart;
    std::string displayName{};
};

// Returns registered options for one slot, filtered to the requested Link age.
// The result is stable and ordered by part ID.
std::vector<CharacterPartMenuOption> GetCharacterPartOptions(party::CharacterPartSlot slot,
                                                              party::CharacterAge age);

// Registers a validated modular part for the in-game character renderer.
bool RegisterCharacterPartDefinition(party::CharacterPartDefinition definition);

// Each local player has an independent appearance; slot 0 is native Link.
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
