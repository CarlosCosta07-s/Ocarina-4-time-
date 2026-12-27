#pragma once

#include <cstdint>
#include <string>

namespace Ocarina4Time {

// Registers the local multiplayer frame hook with Shipwright's GameInteractor.
// Invoked automatically by RegisterShipInitFunc during game initialization.
void RegisterPartyRuntimeBridge();

// Read-only connection state for the Shipwright settings panel.
bool IsOnlineConnected();
bool IsOnlineReady();
bool IsOnlineCapacityRejected();
std::uint32_t GetOnlinePeerId();
std::uint8_t GetOnlineParticipantCount();
std::string GetOnlineStatusMessage();
std::uint32_t GetOnlinePlayerPeerId(std::uint8_t playerId);
std::string GetOnlinePlayerName(std::uint8_t playerId);

} // namespace Ocarina4Time
