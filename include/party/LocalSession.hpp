#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace party {

constexpr std::uint8_t kMaxLocalPlayers = 4;
constexpr std::uint8_t kMaxControllerPorts = 4;

struct LocalPlayerSlot {
    std::uint8_t playerId = 0;
    std::uint8_t controllerPort = 0;
    bool active = false;
};

enum class JoinResult : std::uint8_t {
    Joined,
    AlreadyJoined,
    InvalidControllerPort,
    SessionFull,
};

class LocalSession {
  public:
    LocalSession();

    JoinResult JoinControllerPort(std::uint8_t controllerPort);
    bool LeavePlayer(std::uint8_t playerId);
    bool LeaveControllerPort(std::uint8_t controllerPort);
    void Reset();

    std::optional<std::uint8_t> FindPlayerForControllerPort(std::uint8_t controllerPort) const;
    const LocalPlayerSlot* GetPlayer(std::uint8_t playerId) const;
    const std::array<LocalPlayerSlot, kMaxLocalPlayers>& GetPlayers() const;
    std::uint8_t GetPlayerCount() const;
    bool IsActive() const;

  private:
    std::array<LocalPlayerSlot, kMaxLocalPlayers> mPlayers{};
    std::uint8_t mPlayerCount = 0;
};

struct StickInput {
    float x = 0.0F;
    float y = 0.0F;
};

StickInput NormalizeStick(float x, float y, float deadzone);

} // namespace party
