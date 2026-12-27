#include "party/CharacterMeshBounds.hpp"

#include <cassert>
#include <limits>

int main() {
    party::CharacterMeshBounds bounds{};
    assert(!bounds.IsValid());
    assert(bounds.IncludeVertex({-12.0F, 4.0F, 2.0F}));
    assert(bounds.IncludeVertex({8.0F, -6.0F, 14.0F}));
    assert(bounds.IncludeVertex({0.0F, 3.0F, -9.0F}));
    assert(bounds.IsValid());
    assert(bounds.vertexCount == 3U);
    assert(bounds.minimum.x == -12.0F);
    assert(bounds.minimum.y == -6.0F);
    assert(bounds.minimum.z == -9.0F);
    assert(bounds.maximum.x == 8.0F);
    assert(bounds.maximum.y == 4.0F);
    assert(bounds.maximum.z == 14.0F);

    const std::size_t validCount = bounds.vertexCount;
    assert(!bounds.IncludeVertex({std::numeric_limits<float>::quiet_NaN(), 0.0F, 0.0F}));
    assert(!bounds.IncludeVertex({0.0F, std::numeric_limits<float>::infinity(), 0.0F}));
    assert(bounds.vertexCount == validCount);
    assert(bounds.IsValid());

    party::CharacterMeshBounds singleVertex{};
    assert(singleVertex.IncludeVertex({5.0F, 5.0F, 5.0F}));
    assert(singleVertex.IsValid());
    assert(singleVertex.minimum.x == singleVertex.maximum.x);
    assert(singleVertex.minimum.y == singleVertex.maximum.y);
    assert(singleVertex.minimum.z == singleVertex.maximum.z);
    return 0;
}
