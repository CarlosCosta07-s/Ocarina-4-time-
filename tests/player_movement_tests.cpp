#include "party/PlayerMovement.hpp"

#include <cassert>
#include <cmath>
#include <limits>

int main() {
    using namespace party;

    PlayerState player{};
    PlayerFrameInput input{};
    input.active = true;
    input.move.y = 1.0F;

    UpdatePlayerMovement(player, input, 0.0F, 1.0F / 60.0F);
    assert(player.velocity.z > 0.0F);
    assert(player.position.z > 0.0F);
    assert(std::fabs(player.facingZ - 1.0F) < 0.0001F);

    const float previousSpeed = player.velocity.z;
    input.move = {0.0F, 1.0F};
    UpdatePlayerMovement(player, input, 1.57079632679F, 1.0F / 60.0F);
    assert(player.velocity.z < previousSpeed);
    assert(player.velocity.x > 0.0F);
    assert(player.facingX > 0.99F);

    const Vec3 beforeInactive = player.position;
    input.active = false;
    UpdatePlayerMovement(player, input, 0.0F, 1.0F / 60.0F);
    assert(player.position.x == beforeInactive.x);
    assert(player.position.z == beforeInactive.z);

    input.active = true;
    player.motion = PlayerMotion::Carried;
    const Vec3 beforeCarried = player.position;
    UpdatePlayerMovement(player, input, 0.0F, 1.0F / 60.0F);
    assert(player.position.x == beforeCarried.x);
    assert(player.position.z == beforeCarried.z);

    player.motion = PlayerMotion::Airborne;
    const Vec3 beforeAirborne = player.position;
    UpdatePlayerMovement(player, input, 0.0F, 1.0F / 60.0F);
    assert(player.position.x == beforeAirborne.x);
    assert(player.position.z == beforeAirborne.z);

    player.motion = PlayerMotion::Free;
    input.move = {};
    const float speedBeforeBrake = std::sqrt(player.velocity.x * player.velocity.x +
                                             player.velocity.z * player.velocity.z);
    UpdatePlayerMovement(player, input, 0.0F, 1.0F / 60.0F);
    const float speedAfterBrake = std::sqrt(player.velocity.x * player.velocity.x +
                                            player.velocity.z * player.velocity.z);
    assert(speedAfterBrake < speedBeforeBrake);

    const Vec3 beforeInvalidDelta = player.position;
    UpdatePlayerMovement(player, input, 0.0F, std::numeric_limits<float>::quiet_NaN());
    assert(player.position.x == beforeInvalidDelta.x);
    assert(player.position.z == beforeInvalidDelta.z);

    input.move = {std::numeric_limits<float>::quiet_NaN(), 1.0F};
    UpdatePlayerMovement(player, input, std::numeric_limits<float>::infinity(), 1.0F / 60.0F);
    assert(std::isfinite(player.position.x));
    assert(std::isfinite(player.position.z));

    return 0;
}
