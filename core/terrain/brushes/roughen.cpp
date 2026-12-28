#include "core/terrain/brushes/brushes.h"
#include "core/terrain/noise.h"

// Adds natural bumps, which grow while the mouse is held. The same place always gets the same bumps, so strokes next to
// each other join.
namespace boron::core {

namespace {
void Apply(const Ground& ground, const BrushStep& step) {
    const float size = std::max(step.brush.bump_size, 2 * ground.cell);  // smaller ones would fall between the points
    const float grow = 0.5f * step.Strength() * size * step.seconds;
    ForBrushPoints(ground, step, [&](float& z, float x, float y, float weight) {
        z += grow * weight * (0.75f * Bumps(x / size, y / size) + 0.25f * Bumps(2 * x / size + 31, 2 * y / size + 17));
    });
}
}  // namespace

constinit const BrushSpec kRoughenBrush = {.kind = BrushKind::Roughen, .apply = Apply};

}  // namespace boron::core
