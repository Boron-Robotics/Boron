#include "core/terrain/brushes/brushes.h"

// Lifts the ground, or lowers it with Shift. A wide brush lifts faster, so hills of any size take as long.
namespace boron::core {

namespace {
void Apply(const Ground& ground, const BrushStep& step) {
    const float lift = step.Strength() * step.radius * step.seconds * (step.opposite ? -1.0f : 1.0f);
    ForBrushPoints(ground, step, [&](float& z, float, float, float weight) { z += lift * weight; });
}
}  // namespace

constinit const BrushSpec kRaiseBrush = {.kind = BrushKind::Raise, .has_opposite = true, .apply = Apply};

}  // namespace boron::core
