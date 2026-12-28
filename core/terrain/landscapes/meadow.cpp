#include "core/terrain/landscapes/landscapes.h"
#include "core/terrain/noise.h"

namespace boron::core {

namespace {

// Wide, soft hills. Nowhere too steep for something with legs or wheels.
float Height(const Vec2& at, const LandscapeScale& s) {
    const float wide = std::max(0.42f * s.half, 6 * s.robot), small = 0.31f * wide;
    return 0.09f * wide * Bumps(at.x / wide + 3.4f, at.y / wide + 7.6f) + 0.05f * small * Bumps(at.x / small + 11.3f, at.y / small + 2.7f);
}

}  // namespace

constinit const LandscapeSpec kMeadowLand = {.kind = LandscapeKind::Meadow, .height = Height};

}  // namespace boron::core
