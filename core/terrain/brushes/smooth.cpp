#include "core/terrain/brushes/brushes.h"

// Brings every point closer to the average around it: takes away bumps and softens edges.
namespace boron::core {

namespace {
void Apply(const Ground& ground, const BrushStep& step) {
    const int around = std::clamp(static_cast<int>(std::lround(step.radius / ground.cell / 6)), 1, 8);
    const GroundArea area = AreaAround(ground, step.at, step.at, step.radius);
    if (area.x1 < area.x0 || area.y1 < area.y0) return;
    // Along X first, then along Y. That is much faster than looking at every point around every point.
    const size_t across = static_cast<size_t>(area.x1 - area.x0 + 1);
    const int rows = area.y1 - area.y0 + 1 + 2 * around;
    const float share = 1 / static_cast<float>(2 * around + 1);
    const GroundView& now = ground;  // reads beyond the edge too
    std::vector<float> average(across * static_cast<size_t>(rows));
    for (int row = 0; row < rows; ++row) {
        for (int ix = area.x0; ix <= area.x1; ++ix) {
            float sum = 0;
            for (int d = -around; d <= around; ++d) sum += now.At(ix + d, area.y0 - around + row);
            average[static_cast<size_t>(row) * across + static_cast<size_t>(ix - area.x0)] = sum * share;
        }
    }
    const float closer = step.Approach(12);
    for (int iy = area.y0; iy <= area.y1; ++iy) {
        for (int ix = area.x0; ix <= area.x1; ++ix) {
            const float weight = step.Weight(Distance({ground.XOf(ix), ground.YOf(iy)}, step.at));
            if (weight <= 0) continue;
            float sum = 0;
            for (int d = 0; d <= 2 * around; ++d) sum += average[static_cast<size_t>(iy - area.y0 + d) * across + static_cast<size_t>(ix - area.x0)];
            float& z = ground.At(ix, iy);
            z += (sum * share - z) * closer * weight;
        }
    }
}
}  // namespace

constinit const BrushSpec kSmoothBrush = {.kind = BrushKind::Smooth, .apply = Apply};

}  // namespace boron::core
