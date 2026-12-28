#include "core/terrain/brushes/brushes.h"

// Makes the ground level, at the height where the stroke began or at one the user typed.
namespace boron::core {

namespace {
void Apply(const Ground& ground, const BrushStep& step) {
    const float goal = step.brush.to_height ? step.brush.height : step.before.HeightAt(step.from);
    const float closer = step.Approach(12);
    ForBrushPoints(ground, step, [&](float& z, float, float, float weight) {
        z += (goal - z) * closer * weight;
        if (std::abs(goal - z) < 0.001f) z = goal;  // really level in the end
    });
}
}  // namespace

constinit const BrushSpec kFlattenBrush = {.kind = BrushKind::Flatten, .apply = Apply};

}  // namespace boron::core
