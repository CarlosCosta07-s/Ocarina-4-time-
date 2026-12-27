#pragma once

#include "party/CharacterCustomization.hpp"

#include <array>
#include <string>
#include <vector>

namespace party {

constexpr std::size_t kCharacterCustomizationPlayerCount = 4U;
constexpr std::size_t kMaximumPersistedCharacterParts = 512U;
constexpr std::size_t kMaximumPersistedPartFragments = 64U;
constexpr std::size_t kMaximumCharacterCustomizationFileBytes = 4U * 1024U * 1024U;

struct CharacterCustomizationSaveData {
    std::vector<CharacterPartDefinition> parts{};
    std::array<CharacterAppearance, kCharacterCustomizationPlayerCount> appearances{};
    std::array<CharacterAge, kCharacterCustomizationPlayerCount> ages{};
};

// Versioned, deterministic UTF-8 text format. The output argument is unchanged
// when validation or serialization fails.
bool SerializeCharacterCustomizationSaveData(const CharacterCustomizationSaveData& data,
                                             std::string& output);

// Parses into a temporary catalog first; output is unchanged on malformed,
// unsupported, oversized, or internally inconsistent input.
bool DeserializeCharacterCustomizationSaveData(const std::string& input,
                                               CharacterCustomizationSaveData& output);

} // namespace party
