#pragma once

#include "party/InputBridge.hpp"

#include <cstddef>
#include <cstdint>

namespace party {

// Adapts libultraship's LUS::ControlDeck to the standalone input pipeline.
// It deliberately uses a template so the core does not need to include
// Shipwright/libultraship headers or link against SDL.
class ShipwrightInputAdapter {
  public:
    template <typename ControlDeckType>
    ControllerPadArray Sample(ControlDeckType& controlDeck) {
        return Sample(controlDeck.GetPads(), kMaxControllerPorts, controlDeck.GetControllerBits());
    }

    template <typename PadType>
    ControllerPadArray Sample(const PadType* pads, std::size_t padCount,
                              const std::uint8_t* connectedPorts) {
        const std::uint8_t connectedMask = connectedPorts != nullptr ? *connectedPorts : 0U;
        return mSampler.Sample(pads, padCount, connectedMask);
    }

    void Reset() { mSampler.Reset(); }

  private:
    PadInputSampler mSampler{};
};

} // namespace party
