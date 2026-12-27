#include "party/PartyInteraction.hpp"

#include <algorithm>
#include <cmath>

namespace party {
namespace {

PlayerState* FindPlayer(std::vector<PlayerState>& players, std::uint8_t id) {
    const auto it = std::find_if(players.begin(), players.end(), [id](const PlayerState& player) {
        return player.id == id;
    });
    return it == players.end() ? nullptr : &(*it);
}

float DistanceSquaredXZ(const Vec3& a, const Vec3& b) {
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return dx * dx + dz * dz;
}

} // namespace

bool TryGrab(std::vector<PlayerState>& players, std::uint8_t carrierId, std::uint8_t targetId,
             const InteractionRules& rules) {
    if (carrierId == targetId || !std::isfinite(rules.grabRange) ||
        !std::isfinite(rules.grabVerticalRange) || !std::isfinite(rules.carryOffsetY) ||
        rules.grabRange < 0.0F || rules.grabVerticalRange < 0.0F) {
        return false;
    }

    PlayerState* carrier = FindPlayer(players, carrierId);
    PlayerState* target = FindPlayer(players, targetId);
    if (carrier == nullptr || target == nullptr || carrier->motion != PlayerMotion::Free ||
        target->motion != PlayerMotion::Free || carrier->carrying.has_value() || target->carrying.has_value() ||
        target->carriedBy.has_value()) {
        return false;
    }

    const float horizontalDistanceSquared = DistanceSquaredXZ(carrier->position, target->position);
    const float verticalDistance = std::fabs(target->position.y - carrier->position.y);
    if (!std::isfinite(horizontalDistanceSquared) || !std::isfinite(verticalDistance) ||
        horizontalDistanceSquared > rules.grabRange * rules.grabRange ||
        verticalDistance > rules.grabVerticalRange) {
        return false;
    }

    carrier->carrying = targetId;
    target->carriedBy = carrierId;
    target->motion = PlayerMotion::Carried;
    target->velocity = {};
    target->position = {carrier->position.x, carrier->position.y + rules.carryOffsetY,
                        carrier->position.z};
    return true;
}

bool TossCarried(std::vector<PlayerState>& players, std::uint8_t carrierId,
                 const InteractionRules& rules) {
    PlayerState* carrier = FindPlayer(players, carrierId);
    if (carrier == nullptr || !carrier->carrying.has_value()) {
        return false;
    }

    PlayerState* target = FindPlayer(players, *carrier->carrying);
    carrier->carrying.reset();
    if (target == nullptr || target->carriedBy != carrierId || target->motion != PlayerMotion::Carried) {
        return false;
    }

    float dirX = carrier->facingX;
    float dirZ = carrier->facingZ;
    const float magnitude = std::hypot(dirX, dirZ);
    if (std::isfinite(magnitude) && magnitude > 0.0001F) {
        dirX /= magnitude;
        dirZ /= magnitude;
    } else {
        dirX = 0.0F;
        dirZ = 1.0F;
    }

    if (!std::isfinite(rules.tossSpeed) || !std::isfinite(rules.tossLift) ||
        rules.tossSpeed < 0.0F || rules.tossLift < 0.0F) {
        carrier->carrying = target->id;
        return false;
    }

    const Vec3 tossVelocity{dirX * rules.tossSpeed, rules.tossLift, dirZ * rules.tossSpeed};
    if (!std::isfinite(tossVelocity.x) || !std::isfinite(tossVelocity.y) ||
        !std::isfinite(tossVelocity.z)) {
        carrier->carrying = target->id;
        return false;
    }

    target->carriedBy.reset();
    target->motion = PlayerMotion::Airborne;
    target->velocity = tossVelocity;
    return true;
}

void SanitizeInteractions(std::vector<PlayerState>& players) {
    for (PlayerState& player : players) {
        if (!player.carriedBy.has_value()) {
            continue;
        }

        PlayerState* carrier = FindPlayer(players, *player.carriedBy);
        if (carrier == nullptr || carrier->carrying != player.id ||
            carrier->motion != PlayerMotion::Free || player.motion != PlayerMotion::Carried) {
            player.carriedBy.reset();
            if (player.motion == PlayerMotion::Carried) {
                player.motion = PlayerMotion::Free;
                player.velocity = {};
            }
        }
    }

    for (PlayerState& player : players) {
        if (!player.carrying.has_value()) {
            continue;
        }

        PlayerState* target = FindPlayer(players, *player.carrying);
        if (target == nullptr || target->carriedBy != player.id ||
            target->motion != PlayerMotion::Carried || player.motion != PlayerMotion::Free) {
            player.carrying.reset();
        }
    }
}

void UpdateCarriedPlayers(std::vector<PlayerState>& players, float carryOffsetY, float carryOffsetForward) {
    SanitizeInteractions(players);
    const float safeOffsetY = std::isfinite(carryOffsetY) ? carryOffsetY : 0.0F;
    const float safeOffsetForward = std::isfinite(carryOffsetForward) ? carryOffsetForward : 0.0F;

    for (PlayerState& player : players) {
        if (player.motion != PlayerMotion::Carried || !player.carriedBy.has_value()) {
            continue;
        }

        const PlayerState* carrier = FindPlayer(players, *player.carriedBy);
        if (carrier == nullptr) {
            continue;
        }

        player.position = {
            carrier->position.x + carrier->facingX * safeOffsetForward,
            carrier->position.y + safeOffsetY,
            carrier->position.z + carrier->facingZ * safeOffsetForward,
        };
        player.velocity = {};
        player.facingX = carrier->facingX;
        player.facingZ = carrier->facingZ;
    }
}

void UpdateInteractions(std::vector<PlayerState>& players, float deltaSeconds,
                        const InteractionRules& rules) {
    const float dt = std::isfinite(deltaSeconds) ? std::clamp(deltaSeconds, 0.0F, 0.05F) : 0.0F;
    const float gravity = std::isfinite(rules.gravity) ? rules.gravity : 13.0F;
    const float floorY = std::isfinite(rules.floorY) ? rules.floorY : 0.0F;
    const float carryOffsetY = std::isfinite(rules.carryOffsetY) ? rules.carryOffsetY : 0.0F;

    for (PlayerState& player : players) {
        if (player.motion == PlayerMotion::Carried && player.carriedBy.has_value()) {
            const auto it = std::find_if(players.begin(), players.end(), [&player](const PlayerState& candidate) {
                return candidate.id == *player.carriedBy;
            });

            if (it == players.end() || it->carrying != player.id || it->motion != PlayerMotion::Free) {
                player.carriedBy.reset();
                player.motion = PlayerMotion::Free;
            } else {
                player.position = {it->position.x, it->position.y + carryOffsetY, it->position.z};
            }
        }

        if (player.motion == PlayerMotion::Airborne) {
            player.position.x += player.velocity.x * dt;
            player.position.y += player.velocity.y * dt;
            player.position.z += player.velocity.z * dt;
            player.velocity.y -= gravity * dt;

            if (player.position.y <= floorY) {
                player.position.y = floorY;
                player.velocity = {};
                player.motion = PlayerMotion::Free;
            }
        }
    }
}

} // namespace party
