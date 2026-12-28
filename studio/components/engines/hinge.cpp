#include "studio/components/engines/looks.h"
#include "studio/view/shapes.h"

#include <algorithm>

namespace boron::studio::engines {

namespace {

namespace tk = ui::tokens;
using core::operator*;

void Draw(const Pen& pen, const glm::mat4& at, float size, const glm::vec4& color) {
    pen.Tube(at, size, 0, 0.22f, 1.1f, Darker(color));
    pen.Tube(at, size, 0, 0.5f, 0.4f, color);
}

// Its axis, and the angles it can turn to.
void Guide(const Pen& pen, const EngineScene& scene, float tried) {
    const auto& [p, parts, m, size] = scene;
    const auto& e = p.engines[m.index];
    const glm::vec4 line = Rgba(tk::Warning), limit = Rgba(tk::Danger), faint = Rgba(tk::Warning, 0.4f);
    const glm::vec3 at = ToGlm(m.pose.pos), dir = ToGlm(m.pose.rot * core::Vec3{1, 0, 0});
    pen.Line(at - dir * size * 6.0f, at + dir * size * 6.0f, line);
    // The arc starts where the moved part is, seen from the axis.
    glm::vec3 zero = ToGlm(m.pose.rot * core::Vec3{0, 1, 0});
    if (const auto* part = core::OwningPart(p, m.id)) {
        const glm::vec3 to = glm::vec3(ShapeModel(*part, parts[static_cast<size_t>(part - p.parts.data())])[3]) - at;
        const glm::vec3 across = to - dir * glm::dot(to, dir);
        if (glm::length(across) > size * 0.2f) zero = glm::normalize(across);
    }
    const bool limited = core::HasLimits(e);
    const float radius = size * 6, low = limited ? e.range_min : -180, high = limited ? e.range_max : 180;
    const auto on = [&](float deg) { return at + radius * glm::vec3(glm::rotate(glm::mat4(1.0f), glm::radians(deg), dir) * glm::vec4(zero, 0)); };
    const int steps = std::max(8, static_cast<int>((high - low) / 5));
    for (int i = 0; i < steps; ++i) {
        const float a = low + (high - low) * static_cast<float>(i) / static_cast<float>(steps), b = low + (high - low) * static_cast<float>(i + 1) / static_cast<float>(steps);
        pen.Line(on(a), on(b), line);
        pen.Line(at, on(b), Rgba(tk::Warning, 0.15f));
    }
    if (limited) for (const float deg : {low, high}) pen.Line(at, on(deg), limit);
    pen.Line(at, on(0), faint);
    pen.Line(at, on(tried), line);
}

}  // namespace

constinit const EngineLook kHinge = {
    .kind = core::EngineKind::Hinge,
    .icon = ui::AssetIcon::Hinge,
    .asset = "Hinge_Engine",
    .part = "field.moves",
    .max_force = "field.max_torque",
    .force = "live.torque",
    .force_history = "live.torque_history",
    .hold = "blueprint.stays_at",
    .sets = "engine_sets.angle",
    .sets_hint = "inspector.goes_to_angle",
    .lowest = "field.lowest_angle",
    .highest = "field.highest_angle",
    .most_force = 10000,
    .farthest = 360,
    .slider = 180,
    .try_to = 180,
    .decimals = 1,
    .draw = Draw,
    .guide = Guide,
};

}  // namespace boron::studio::engines
