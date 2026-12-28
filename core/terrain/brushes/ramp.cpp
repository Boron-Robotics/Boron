#include "core/terrain/brushes/brushes.h"

// An even slope from where the stroke began to where it ends, between the heights the ground has there.
namespace boron::core {

namespace {
void Apply(const Ground& ground, const BrushStep& step) {
    const Vec2 a = step.from, b = step.at;
    const float length = Distance(a, b);
    if (length < ground.cell) return;
    const float low = step.before.HeightAt(a), high = step.before.HeightAt(b);
    const GroundArea area = AreaAround(ground, a, b, step.radius);
    for (int iy = area.y0; iy <= area.y1; ++iy) {
        for (int ix = area.x0; ix <= area.x1; ++ix) {
            const Vec2 at = {ground.XOf(ix), ground.YOf(iy)};
            const float along = std::clamp(((at.x - a.x) * (b.x - a.x) + (at.y - a.y) * (b.y - a.y)) / (length * length), 0.0f, 1.0f);
            const float weight = step.Weight(Distance(at, {std::lerp(a.x, b.x, along), std::lerp(a.y, b.y, along)}));
            float& z = ground.At(ix, iy);
            z = std::lerp(z, std::lerp(low, high, along), weight);
        }
    }
}
}  // namespace

constinit const BrushSpec kRampBrush = {.kind = BrushKind::Ramp, .one_shape = true, .apply = Apply};

}  // namespace boron::core
