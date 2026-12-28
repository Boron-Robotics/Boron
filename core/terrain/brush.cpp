#include "core/terrain/brush.h"

#include "core/scene_ops.h"
#include "core/terrain/brushes/brushes.h"

namespace boron::core {

namespace {
constexpr const BrushSpec* kAll[] = {&kRaiseBrush, &kSmoothBrush, &kFlattenBrush, &kRoughenBrush, &kRampBrush, &kStampBrush};
constexpr float kFarthest = 1000;  // m up or down, so that nothing can grow without end
}  // namespace

const BrushSpec& SpecOf(BrushKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const BrushSpec* const> AllBrushSpecs() { return kAll; }

void SetUsualSizes(const ProjectData& p, Brush& b) {
    if (b.size <= 0) {
        b.size = 12 * p.terrain_cell_size;
        // Something the robot can drive or walk over, but wide enough to have a shape.
        if (const auto robot = BoundsOf(p, kRobotId)) {
            const float across = std::max(robot->hi[0] - robot->lo[0], robot->hi[1] - robot->lo[1]);
            b.size = std::clamp(std::round(4 * across * 10) / 10, 4 * p.terrain_cell_size, b.size);
        }
    }
    if (b.bump_size <= 0) b.bump_size = b.size / 3;
    if (b.stamp_height <= 0) b.stamp_height = b.size / 8;
}

float RadiusOf(const GroundView& ground, const Brush& brush) { return std::max(0.5f * brush.size, ground.cell); }

float BrushStep::Weight(float distance) const {
    const float inner = radius * (1 - 0.01f * brush.edge);
    if (distance <= inner) return 1;
    if (distance >= radius) return 0;
    const float t = (radius - distance) / (radius - inner);
    return t * t * (3 - 2 * t);
}

BrushStroke::BrushStroke(const ProjectData& p, const Brush& brush, const Vec2& from)
    : brush_(brush), from_(from), at_(from), before_(p.terrain_heights), standing_(p) {}

bool BrushStroke::Move(ProjectData& p, const Vec2& to, float seconds, bool opposite) {
    const Ground ground(p);
    if (!ground || before_.size() != p.terrain_heights.size()) return false;
    const BrushSpec& spec = SpecOf(brush_.kind);
    const bool same = started_ && to.x == at_.x && to.y == at_.y && opposite == opposite_;
    if (spec.one_shape && same) return false;
    BrushStep step = {brush_, Before(p), from_, to, RadiusOf(ground, brush_), seconds, opposite && spec.has_opposite};
    if (spec.one_shape) {
        std::copy(before_.begin(), before_.end(), ground.out);
        spec.apply(ground, step);
    } else {
        // A fast mouse must not leave gaps.
        const int steps = std::clamp(static_cast<int>(std::ceil(4 * Distance(at_, to) / step.radius)), 1, 64);
        step.seconds = seconds / static_cast<float>(steps);
        for (int i = 1; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            step.at = {std::lerp(at_.x, to.x, t), std::lerp(at_.y, to.y, t)};
            spec.apply(ground, step);
        }
    }
    for (float& z : p.terrain_heights) z = std::clamp(z, -kFarthest, kFarthest);
    standing_.Follow(p);
    at_ = to;
    started_ = true;
    opposite_ = opposite;
    return true;
}

}  // namespace boron::core
