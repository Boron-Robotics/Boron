#include "core/terrain/brushes/brushes.h"
#include "core/terrain/stamps.h"

// Puts a finished shape of an exact size on the ground. While the button is held it can still be moved.
namespace boron::core {

namespace {
void Apply(const Ground& ground, const BrushStep& step) {
    const StampSpec& stamp = SpecOf(step.brush.stamp);
    const float turn = step.brush.turn * kDegToRad, c = std::cos(turn), s = std::sin(turn);
    const float height = step.brush.stamp_height * (step.opposite ? -1.0f : 1.0f);
    const GroundArea area = AreaAround(ground, step.at, step.at, 1.42f * step.radius);  // to the corners of a square
    for (int iy = area.y0; iy <= area.y1; ++iy) {
        for (int ix = area.x0; ix <= area.x1; ++ix) {
            const float x = (ground.XOf(ix) - step.at.x) / step.radius, y = (ground.YOf(iy) - step.at.y) / step.radius;
            ground.At(ix, iy) += height * stamp.shape(c * x + s * y, c * y - s * x);
        }
    }
}
}  // namespace

constinit const BrushSpec kStampBrush = {.kind = BrushKind::Stamp, .one_shape = true, .has_opposite = true, .apply = Apply};

}  // namespace boron::core
