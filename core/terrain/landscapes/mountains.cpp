#include "core/terrain/landscapes/landscapes.h"
#include "core/terrain/noise.h"

namespace boron::core {

namespace {

// A sharp edge where Bumps() is 0: from 0 to 1.
float Ridge(float x, float y) { return 1 - std::abs(Bumps(x, y)); }

// A winding valley along X, between two rows of mountains.
float Height(const Vec2& at, const LandscapeScale& s) {
    const float x = at.x / s.half, y = at.y / s.half;
    const float away = std::abs(y - 0.07f * std::sin(2.6f * x)) + 0.05f * Bumps(3 * x + 4.1f, 3 * y + 9.2f);
    const float rise = Ease((away - 0.22f) / 0.7f);
    const float peaks = 0.62f * Ridge(2.1f * x + 7.3f, 2.1f * y + 3.6f) + 0.26f * Ridge(4.7f * x + 1.9f, 4.7f * y + 5.3f) + 0.12f * Ridge(10.3f * x + 8.4f, 10.3f * y + 2.8f);
    return s.half * (0.62f * rise * peaks * peaks + 0.006f * Bumps(4 * x + 6.6f, 4 * y + 1.1f));
}

}  // namespace

constinit const LandscapeSpec kMountainsLand = {.kind = LandscapeKind::Mountains, .height = Height};

}  // namespace boron::core
