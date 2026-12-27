#pragma once

#include "party/Types.hpp"

#include <cmath>
#include <cstddef>
#include <limits>

namespace party {

// Accumulates a finite axis-aligned bound from source mesh vertices.
// Invalid coordinates are rejected rather than contaminating later transforms.
struct CharacterMeshBounds {
    Vec3 minimum{};
    Vec3 maximum{};
    std::size_t vertexCount = 0U;
    bool hasVertices = false;

    bool IncludeVertex(const Vec3& vertex) noexcept {
        if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y) || !std::isfinite(vertex.z) ||
            vertexCount == std::numeric_limits<std::size_t>::max()) {
            return false;
        }

        if (!hasVertices) {
            minimum = vertex;
            maximum = vertex;
            hasVertices = true;
        } else {
            minimum.x = vertex.x < minimum.x ? vertex.x : minimum.x;
            minimum.y = vertex.y < minimum.y ? vertex.y : minimum.y;
            minimum.z = vertex.z < minimum.z ? vertex.z : minimum.z;
            maximum.x = vertex.x > maximum.x ? vertex.x : maximum.x;
            maximum.y = vertex.y > maximum.y ? vertex.y : maximum.y;
            maximum.z = vertex.z > maximum.z ? vertex.z : maximum.z;
        }

        ++vertexCount;
        return true;
    }

    bool IsValid() const noexcept {
        return hasVertices && vertexCount > 0U &&
               std::isfinite(minimum.x) && std::isfinite(minimum.y) && std::isfinite(minimum.z) &&
               std::isfinite(maximum.x) && std::isfinite(maximum.y) && std::isfinite(maximum.z) &&
               minimum.x <= maximum.x && minimum.y <= maximum.y && minimum.z <= maximum.z;
    }
};

} // namespace party
