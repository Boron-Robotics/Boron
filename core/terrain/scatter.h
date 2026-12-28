#pragma once

#include "core/terrain/ground.h"
#include "core/terrain/noise.h"

#include <numbers>

// Things strewn over the ground, such as rocks and craters.
namespace boron::core {

struct Scattered {
    Vec2 at;         // the point, seen from the middle of the thing: from -1 to 1 across it
    float radius;    // m
    Vec2 middle;     // where it is on the map
};

struct Scatter {
    float spacing = 10;           // m: at most one in every square of this size
    float smallest = 1, largest = 2;  // m: radius. More small ones than large ones. At most half the spacing
    float share = 1;              // of the squares that have one
    float seed = 0;
};

// Calls `fn(const Scattered&)` for everything that covers this point.
template <typename Fn>
void ForScattered(const Vec2& p, const Scatter& s, Fn&& fn) {
    // At whole numbers, Bumps() is a dice from -1 to 1.
    const auto dice = [&](float ix, float iy, float which) { return 0.5f + 0.5f * Bumps(ix + 101 * which + s.seed, iy - 57 * which); };
    const float cx = std::floor(p.x / s.spacing), cy = std::floor(p.y / s.spacing);
    for (float iy = cy - 1; iy <= cy + 1; ++iy) {
        for (float ix = cx - 1; ix <= cx + 1; ++ix) {
            if (dice(ix, iy, 1) > s.share) continue;
            const float size = dice(ix, iy, 2), radius = std::lerp(s.smallest, s.largest, size * size);
            const Vec2 middle = {(ix + dice(ix, iy, 3)) * s.spacing, (iy + dice(ix, iy, 4)) * s.spacing};
            const float dx = (p.x - middle.x) / radius, dy = (p.y - middle.y) / radius;
            if (dx * dx + dy * dy > 1) continue;
            const float turn = 2 * std::numbers::pi_v<float> * dice(ix, iy, 5), c = std::cos(turn), n = std::sin(turn);
            fn(Scattered{{c * dx + n * dy, c * dy - n * dx}, radius, middle});
        }
    }
}

}  // namespace boron::core
