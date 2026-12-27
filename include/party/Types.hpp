#pragma once

#include <cstdint>
#include <optional>

namespace party {

struct Vec3 {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
};

enum class PlayerMotion : std::uint8_t {
    Free,
    Carried,
    Airborne,
};

struct PlayerState {
    std::uint8_t id = 0;
    Vec3 position{};
    Vec3 velocity{};
    float facingX = 0.0F;
    float facingZ = 1.0F;
    PlayerMotion motion = PlayerMotion::Free;
    std::optional<std::uint8_t> carrying{};
    std::optional<std::uint8_t> carriedBy{};
};

} // namespace party
