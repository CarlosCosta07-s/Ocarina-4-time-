#include "party/CharacterCustomizationPersistence.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace party {
namespace {

constexpr std::string_view kFileHeader = "O4T_CUSTOMIZATION\t1";
constexpr std::size_t kMaximumPersistedStringBytes = 4096U;
constexpr std::size_t kMaximumPersistedFragments = 4096U;

bool IsValidAge(CharacterAge age) {
    return age == CharacterAge::Child || age == CharacterAge::Adult;
}

std::string EncodeField(const std::string& value) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string encoded;
    encoded.reserve(value.size());

    for (unsigned char character : value) {
        const bool safe = (character >= 'a' && character <= 'z') ||
                          (character >= 'A' && character <= 'Z') ||
                          (character >= '0' && character <= '9') ||
                          character == '-' || character == '_' ||
                          character == '.' || character == '/' || character == '~';
        if (safe) {
            encoded.push_back(static_cast<char>(character));
        } else {
            encoded.push_back('%');
            encoded.push_back(kHex[(character >> 4U) & 0x0FU]);
            encoded.push_back(kHex[character & 0x0FU]);
        }
    }
    return encoded;
}

int HexValue(char value) {
    if (value >= '0' && value <= '9') {
        return value - '0';
    }
    if (value >= 'a' && value <= 'f') {
        return value - 'a' + 10;
    }
    if (value >= 'A' && value <= 'F') {
        return value - 'A' + 10;
    }
    return -1;
}

bool DecodeField(std::string_view encoded, std::string& output) {
    if (encoded.size() > kMaximumPersistedStringBytes * 3U) {
        return false;
    }

    std::string decoded;
    decoded.reserve(encoded.size());
    for (std::size_t index = 0U; index < encoded.size(); ++index) {
        unsigned char character = static_cast<unsigned char>(encoded[index]);
        if (character == '%') {
            if (index + 2U >= encoded.size()) {
                return false;
            }
            const int high = HexValue(encoded[index + 1U]);
            const int low = HexValue(encoded[index + 2U]);
            if (high < 0 || low < 0) {
                return false;
            }
            character = static_cast<unsigned char>((high << 4) | low);
            index += 2U;
        }
        if (character == 0U || character == '\n' || character == '\r') {
            return false;
        }
        decoded.push_back(static_cast<char>(character));
        if (decoded.size() > kMaximumPersistedStringBytes) {
            return false;
        }
    }

    output = std::move(decoded);
    return true;
}

std::vector<std::string_view> SplitFields(std::string_view line) {
    std::vector<std::string_view> fields;
    std::size_t start = 0U;
    while (true) {
        const std::size_t separator = line.find('\t', start);
        if (separator == std::string_view::npos) {
            fields.push_back(line.substr(start));
            break;
        }
        fields.push_back(line.substr(start, separator - start));
        start = separator + 1U;
    }
    return fields;
}

template <typename T>
bool ParseUnsigned(std::string_view text, T& output) {
    if (text.empty()) {
        return false;
    }
    T candidate{};
    const char* const begin = text.data();
    const char* const end = begin + text.size();
    const auto result = std::from_chars(begin, end, candidate);
    if (result.ec != std::errc{} || result.ptr != end) {
        return false;
    }
    output = candidate;
    return true;
}

bool ParseFloat(std::string_view text, float& output) {
    if (text.empty()) {
        return false;
    }
    std::istringstream stream{std::string(text)};
    stream.imbue(std::locale::classic());
    float candidate = 0.0F;
    stream >> candidate;
    if (!stream || !std::isfinite(candidate) || stream.peek() != std::char_traits<char>::eof()) {
        return false;
    }
    output = candidate;
    return true;
}

bool FloatToString(float value, std::string& output) {
    if (!std::isfinite(value)) {
        return false;
    }
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::setprecision(std::numeric_limits<float>::max_digits10) << value;
    if (!stream) {
        return false;
    }
    output = stream.str();
    return true;
}

void AppendLine(std::ostringstream& stream, const std::vector<std::string>& fields) {
    for (std::size_t index = 0U; index < fields.size(); ++index) {
        if (index != 0U) {
            stream << '\t';
        }
        stream << fields[index];
    }
    stream << '\n';
}

void AppendVec3(const Vec3& value, std::vector<std::string>& fields, bool& valid) {
    std::string component;
    for (float axis : {value.x, value.y, value.z}) {
        if (!FloatToString(axis, component)) {
            valid = false;
            return;
        }
        fields.push_back(component);
    }
}

void AppendBounds(const CharacterBounds& value, std::vector<std::string>& fields, bool& valid) {
    AppendVec3(value.minimum, fields, valid);
    if (valid) {
        AppendVec3(value.maximum, fields, valid);
    }
}

bool ValidateSaveData(const CharacterCustomizationSaveData& data) {
    if (data.parts.size() > kMaximumPersistedCharacterParts) {
        return false;
    }

    CharacterPartCatalog catalog;
    std::size_t fragmentCount = 0U;
    for (const CharacterPartDefinition& part : data.parts) {
        if (part.meshes.size() > kMaximumPersistedPartFragments ||
            part.displayName.size() > kMaximumPersistedStringBytes ||
            part.sourceModelName.size() > kMaximumPersistedStringBytes ||
            part.sourceSkeletonPath.size() > kMaximumPersistedStringBytes) {
            return false;
        }
        fragmentCount += part.meshes.size();
        if (fragmentCount > kMaximumPersistedFragments ||
            !catalog.RegisterPart(part)) {
            return false;
        }
        for (const CharacterPartMeshFragment& fragment : part.meshes) {
            if (fragment.sourceModelName.size() > kMaximumPersistedStringBytes ||
                fragment.sourceSkeletonPath.size() > kMaximumPersistedStringBytes ||
                fragment.sourceDisplayListPath.size() > kMaximumPersistedStringBytes ||
                fragment.secondaryDisplayListPath.size() > kMaximumPersistedStringBytes) {
                return false;
            }
        }
    }

    for (std::size_t player = 0U; player < kCharacterCustomizationPlayerCount; ++player) {
        CharacterAssembly assembly{};
        if (!IsValidAge(data.ages[player]) ||
            !BuildCharacterAssembly(data.appearances[player], data.ages[player], catalog, assembly)) {
            return false;
        }
    }
    return true;
}

bool ParsePartRecord(const std::vector<std::string_view>& fields,
                     CharacterPartDefinition& output,
                     std::size_t& expectedMeshCount) {
    if (fields.size() != 8U) {
        return false;
    }

    CharacterPartDefinition candidate{};
    std::uint32_t id = 0U;
    std::uint32_t slot = 0U;
    std::uint32_t ageMask = 0U;
    std::uint32_t meshCount = 0U;
    if (!ParseUnsigned(fields[1], id) || id == 0U ||
        id > std::numeric_limits<std::uint16_t>::max() ||
        !ParseUnsigned(fields[2], slot) || slot >= kCharacterPartSlotCount ||
        !ParseUnsigned(fields[3], ageMask) || ageMask > 0xFFU ||
        !ParseUnsigned(fields[4], meshCount) || meshCount == 0U ||
        meshCount > kMaximumPersistedPartFragments ||
        !DecodeField(fields[5], candidate.displayName) ||
        !DecodeField(fields[6], candidate.sourceModelName) ||
        !DecodeField(fields[7], candidate.sourceSkeletonPath)) {
        return false;
    }

    candidate.id = static_cast<std::uint16_t>(id);
    candidate.slot = static_cast<CharacterPartSlot>(slot);
    candidate.supportedAgeMask = static_cast<std::uint8_t>(ageMask);
    expectedMeshCount = meshCount;
    output = std::move(candidate);
    return true;
}

bool ParseMeshRecord(const std::vector<std::string_view>& fields,
                     CharacterPartMeshFragment& output) {
    if (fields.size() != 29U) {
        return false;
    }

    CharacterPartMeshFragment candidate{};
    std::uint32_t limb = 0U;
    std::uint32_t attachment = 0U;
    std::uint32_t replace = 0U;
    if (!ParseUnsigned(fields[1], limb) || limb == 0U ||
        limb > std::numeric_limits<std::uint16_t>::max() ||
        !ParseUnsigned(fields[2], attachment) ||
        attachment >= static_cast<std::uint32_t>(CharacterAttachmentPoint::Count) ||
        !ParseUnsigned(fields[3], replace) || replace > 1U ||
        !DecodeField(fields[4], candidate.sourceModelName) ||
        !DecodeField(fields[5], candidate.sourceSkeletonPath) ||
        !DecodeField(fields[6], candidate.sourceDisplayListPath) ||
        !DecodeField(fields[7], candidate.secondaryDisplayListPath)) {
        return false;
    }

    candidate.sourceLimbIndex = static_cast<std::uint16_t>(limb);
    candidate.targetAttachment = static_cast<CharacterAttachmentPoint>(attachment);
    candidate.replaceTargetLimb = replace == 1U;

    std::array<float, 21U> values{};
    for (std::size_t index = 0U; index < values.size(); ++index) {
        if (!ParseFloat(fields[index + 8U], values[index])) {
            return false;
        }
    }

    candidate.sourceBounds.minimum = {values[0], values[1], values[2]};
    candidate.sourceBounds.maximum = {values[3], values[4], values[5]};
    candidate.targetBounds.minimum = {values[6], values[7], values[8]};
    candidate.targetBounds.maximum = {values[9], values[10], values[11]};
    candidate.sourceAnchor = {values[12], values[13], values[14]};
    candidate.targetAnchor = {values[15], values[16], values[17]};
    candidate.rotationOffsetRadians = {values[18], values[19], values[20]};
    output = std::move(candidate);
    return true;
}

} // namespace

bool SerializeCharacterCustomizationSaveData(const CharacterCustomizationSaveData& data,
                                             std::string& output) {
    if (!ValidateSaveData(data)) {
        return false;
    }

    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << kFileHeader << '\n';

    for (const CharacterPartDefinition& part : data.parts) {
        AppendLine(stream, {
            "PART",
            std::to_string(part.id),
            std::to_string(static_cast<std::uint8_t>(part.slot)),
            std::to_string(part.supportedAgeMask),
            std::to_string(part.meshes.size()),
            EncodeField(part.displayName),
            EncodeField(part.sourceModelName),
            EncodeField(part.sourceSkeletonPath),
        });

        for (const CharacterPartMeshFragment& fragment : part.meshes) {
            std::vector<std::string> fields{
                "MESH",
                std::to_string(fragment.sourceLimbIndex),
                std::to_string(static_cast<std::uint8_t>(fragment.targetAttachment)),
                fragment.replaceTargetLimb ? "1" : "0",
                EncodeField(fragment.sourceModelName),
                EncodeField(fragment.sourceSkeletonPath),
                EncodeField(fragment.sourceDisplayListPath),
                EncodeField(fragment.secondaryDisplayListPath),
            };
            bool valid = true;
            AppendBounds(fragment.sourceBounds, fields, valid);
            if (valid) {
                AppendBounds(fragment.targetBounds, fields, valid);
            }
            if (valid) {
                AppendVec3(fragment.sourceAnchor, fields, valid);
            }
            if (valid) {
                AppendVec3(fragment.targetAnchor, fields, valid);
            }
            if (valid) {
                AppendVec3(fragment.rotationOffsetRadians, fields, valid);
            }
            if (!valid || fields.size() != 29U) {
                return false;
            }
            AppendLine(stream, fields);
        }
    }

    for (std::size_t player = 0U; player < kCharacterCustomizationPlayerCount; ++player) {
        std::vector<std::string> fields{
            "APPEARANCE",
            std::to_string(player),
            std::to_string(static_cast<std::uint8_t>(data.ages[player])),
        };
        for (std::uint16_t partId : data.appearances[player].partIds) {
            fields.push_back(std::to_string(partId));
        }
        AppendLine(stream, fields);
    }
    AppendLine(stream, {"END"});

    const std::string candidate = stream.str();
    if (candidate.size() > kMaximumCharacterCustomizationFileBytes) {
        return false;
    }
    output = candidate;
    return true;
}

bool DeserializeCharacterCustomizationSaveData(const std::string& input,
                                               CharacterCustomizationSaveData& output) {
    if (input.empty() || input.size() > kMaximumCharacterCustomizationFileBytes) {
        return false;
    }

    CharacterCustomizationSaveData candidate{};
    CharacterPartCatalog validationCatalog;
    std::array<bool, kCharacterCustomizationPlayerCount> appearanceSeen{};
    bool hasCurrentPart = false;
    bool hasSeenAppearance = false;
    bool ended = false;
    std::size_t expectedMeshCount = 0U;
    std::size_t totalFragments = 0U;
    CharacterPartDefinition currentPart{};

    auto finishCurrentPart = [&]() -> bool {
        if (!hasCurrentPart) {
            return true;
        }
        if (currentPart.meshes.size() != expectedMeshCount ||
            totalFragments + currentPart.meshes.size() > kMaximumPersistedFragments ||
            !validationCatalog.RegisterPart(currentPart)) {
            return false;
        }
        totalFragments += currentPart.meshes.size();
        candidate.parts.push_back(std::move(currentPart));
        currentPart = {};
        expectedMeshCount = 0U;
        hasCurrentPart = false;
        return candidate.parts.size() <= kMaximumPersistedCharacterParts;
    };

    std::istringstream inputStream(input);
    std::string line;
    std::size_t lineNumber = 0U;
    while (std::getline(inputStream, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }
        if (ended) {
            return false;
        }
        if (lineNumber == 1U) {
            if (line != kFileHeader) {
                return false;
            }
            continue;
        }

        const std::vector<std::string_view> fields = SplitFields(line);
        if (fields.empty()) {
            return false;
        }

        if (fields[0] == "PART") {
            if (hasSeenAppearance || !finishCurrentPart() ||
                candidate.parts.size() >= kMaximumPersistedCharacterParts) {
                return false;
            }
            CharacterPartDefinition parsed{};
            if (!ParsePartRecord(fields, parsed, expectedMeshCount)) {
                return false;
            }
            currentPart = std::move(parsed);
            hasCurrentPart = true;
        } else if (fields[0] == "MESH") {
            if (hasSeenAppearance || !hasCurrentPart ||
                currentPart.meshes.size() >= expectedMeshCount) {
                return false;
            }
            CharacterPartMeshFragment parsed{};
            if (!ParseMeshRecord(fields, parsed)) {
                return false;
            }
            currentPart.meshes.push_back(std::move(parsed));
        } else if (fields[0] == "APPEARANCE") {
            if (fields.size() != 3U + kCharacterPartSlotCount ||
                !finishCurrentPart()) {
                return false;
            }
            hasSeenAppearance = true;

            std::uint32_t player = 0U;
            std::uint32_t age = 0U;
            if (!ParseUnsigned(fields[1], player) ||
                player >= kCharacterCustomizationPlayerCount ||
                appearanceSeen[player] || !ParseUnsigned(fields[2], age) || age > 1U) {
                return false;
            }
            candidate.ages[player] = static_cast<CharacterAge>(age);
            for (std::size_t slot = 0U; slot < kCharacterPartSlotCount; ++slot) {
                std::uint32_t partId = 0U;
                if (!ParseUnsigned(fields[slot + 3U], partId) ||
                    partId > std::numeric_limits<std::uint16_t>::max()) {
                    return false;
                }
                candidate.appearances[player].partIds[slot] =
                    static_cast<std::uint16_t>(partId);
            }
            appearanceSeen[player] = true;
        } else if (fields[0] == "END") {
            if (fields.size() != 1U || !finishCurrentPart() ||
                !std::all_of(appearanceSeen.begin(), appearanceSeen.end(),
                             [](bool seen) { return seen; })) {
                return false;
            }
            ended = true;
        } else {
            return false;
        }
    }

    if (!ended || !ValidateSaveData(candidate)) {
        return false;
    }
    output = std::move(candidate);
    return true;
}

} // namespace party
