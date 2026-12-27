#pragma once

namespace Ocarina4Time {

// Registers the local multiplayer frame hook with Shipwright's GameInteractor.
// Invoked automatically by RegisterShipInitFunc during game initialization.
void RegisterPartyRuntimeBridge();

} // namespace Ocarina4Time
