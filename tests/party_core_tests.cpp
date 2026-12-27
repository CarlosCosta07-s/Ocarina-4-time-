#include "party/PartyInteraction.hpp"
#include "party/SplitScreen.hpp"

#include <cassert>
#include <stdexcept>
#include <vector>

int main() {
    using namespace party;

    const auto one = ComputeViewports(1920, 1080, 1);
    assert(one.size() == 1 && one[0].width == 1920 && one[0].height == 1080);

    const auto two = ComputeViewports(1920, 1080, 2);
    assert(two.size() == 2);
    assert(two[0].width + two[1].width == 1920);
    assert(two[0].height == 1080 && two[1].height == 1080);

    const auto twoStacked = ComputeViewports(1920, 1080, 2, TwoPlayerLayout::Stacked);
    assert(twoStacked.size() == 2);
    assert(twoStacked[0].height + twoStacked[1].height == 1080);

    const auto three = ComputeViewports(1920, 1080, 3);
    assert(three.size() == 3);
    assert(three[0].width + three[1].width == 1920);
    assert(three[0].height + three[2].height == 1080);

    const auto four = ComputeViewports(1920, 1080, 4);
    assert(four.size() == 4);
    assert(four[0].width + four[1].width == 1920);
    assert(four[0].height + four[2].height == 1080);

    const auto odd = ComputeViewports(1919, 1079, 4);
    assert(odd.size() == 4);
    assert(odd[0].width + odd[1].width == 1919);
    assert(odd[0].height + odd[2].height == 1079);

    bool rejected = false;
    try {
        (void)ComputeViewports(1920, 1080, 5);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    assert(rejected);

    rejected = false;
    try {
        (void)ComputeViewports(0, 1080, 2);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    assert(rejected);

    PlayerState player0;
    player0.id = 0;
    player0.position = {0.0F, 0.0F, 0.0F};
    player0.facingX = 0.0F;
    player0.facingZ = 1.0F;

    PlayerState player1;
    player1.id = 1;
    player1.position = {0.5F, 0.0F, 0.0F};

    std::vector<PlayerState> players = {player0, player1};
    assert(!TryGrab(players, 0, 0));
    assert(TryGrab(players, 0, 1));
    assert(players[0].carrying == 1);
    assert(players[1].motion == PlayerMotion::Carried);
    assert(!TryGrab(players, 0, 1));
    assert(TossCarried(players, 0));
    assert(!players[0].carrying.has_value());
    assert(players[1].motion == PlayerMotion::Airborne);

    for (int frame = 0; frame < 300 && players[1].motion == PlayerMotion::Airborne; ++frame) {
        UpdateInteractions(players, 1.0F / 60.0F);
    }
    assert(players[1].motion == PlayerMotion::Free);
    assert(players[1].position.y == 0.0F);

    PlayerState carrier;
    carrier.id = 2;
    PlayerState passenger;
    passenger.id = 3;
    passenger.position = {0.2F, 0.0F, 0.0F};
    std::vector<PlayerState> abandoned = {carrier, passenger};
    assert(TryGrab(abandoned, 2, 3));
    abandoned.erase(abandoned.begin());
    UpdateInteractions(abandoned, 1.0F / 60.0F);
    assert(abandoned[0].motion == PlayerMotion::Free);
    assert(!abandoned[0].carriedBy.has_value());

    return 0;
}
