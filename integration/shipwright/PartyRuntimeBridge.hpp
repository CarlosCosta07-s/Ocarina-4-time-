#pragma once

#include <cstdint>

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

} // namespace Ocarina4Time
