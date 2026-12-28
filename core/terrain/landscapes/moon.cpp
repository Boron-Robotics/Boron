#include "core/terrain/landscapes/landscapes.h"
#include "core/terrain/scatter.h"
#include "core/terrain/stamps.h"

namespace boron::core {

namespace {

// Craters of every size on soft ground.
float Height(const Vec2& at, const LandscapeScale& s) {
    const float wide = 0.6f * s.half;
    float z = 0.05f * wide * Bumps(at.x / wide + 1.6f, at.y / wide + 4.9f);
    const auto craters = [&](const Scatter& scatter) {
        ForScattered(at, scatter, [&](const Scattered& crater) { z += 0.17f * crater.radius * SpecOf(StampKind::Crater).shape(crater.at.x, crater.at.y); });
    };
    const float small = std::max({0.035f * s.half, 1.2f * s.robot, 4 * s.cell});
    craters({.spacing = 0.75f * s.half, .smallest = 0.2f * s.half, .largest = 0.36f * s.half, .share = 0.8f, .seed = 5});
    craters({.spacing = 0.3f * s.half, .smallest = 0.06f * s.half, .largest = 0.14f * s.half, .share = 0.6f, .seed = 29});
    craters({.spacing = 3.5f * small, .smallest = 0.8f * small, .largest = 1.6f * small, .share = 0.5f, .seed = 83});
    return z;
}

}  // namespace

constinit const LandscapeSpec kMoonLand = {.kind = LandscapeKind::Moon, .height = Height};

}  // namespace boron::core
