#include "studio/components/engines/looks.h"

namespace boron::studio::engines {

namespace {

namespace tk = ui::tokens;
using core::operator*;

void Draw(const Pen& pen, const glm::mat4& at, float size, const glm::vec4& color) {
    pen.Tube(at, size, -0.5f, 0.4f, 0.6f, color);
    pen.Tube(at, size, 0.5f, 0.18f, 0.7f, Darker(color));
}

// How far it can slide.
void Guide(const Pen& pen, const EngineScene& scene, float tried) {
    const auto& [p, parts, m, size] = scene;
    const auto& e = p.engines[m.index];
    const glm::vec4 line = Rgba(tk::Warning), limit = Rgba(tk::Danger);
    const glm::vec3 at = ToGlm(m.pose.pos), dir = ToGlm(m.pose.rot * core::Vec3{1, 0, 0});
    const bool limited = core::HasLimits(e);
    // `m` is where it is now, so the line starts from where it is at 0.
    const float low = limited ? e.range_min : -size * 8, high = limited ? e.range_max : size * 8;
    const glm::vec3 side = ToGlm(m.pose.rot * core::Vec3{0, 1, 0}) * size * 1.2f, up = ToGlm(m.pose.rot * core::Vec3{0, 0, 1}) * size * 1.2f;
    pen.Line(at + dir * low, at + dir * high, line);
    const auto tick = [&](float x, const glm::vec4& c) {
        pen.Line(at + dir * x - side, at + dir * x + side, c);
        pen.Line(at + dir * x - up, at + dir * x + up, c);
    };
    if (limited) for (const float x : {low, high}) tick(x, limit);
    else for (const float x : {low, high}) pen.Arrow(at, at + dir * x, line);
    tick(tried, line);
}

}  // namespace

constinit const EngineLook kPiston = {
    .kind = core::EngineKind::Piston,
    .icon = ui::AssetIcon::Piston,
    .asset = "Piston_Engine",
    .part = "field.moves",
    .max_force = "field.max_force",
    .force = "live.force",
    .force_history = "live.force_history",
    .hold = "blueprint.stays_at",
    .sets = "engine_sets.position",
    .sets_hint = "inspector.goes_to_position",
    .lowest = "field.shortest",
    .highest = "field.longest",
    .farthest = 100,
    .try_to = 1,
    .decimals = 3,
    .draw = Draw,
    .guide = Guide,
};

}  // namespace boron::studio::engines
