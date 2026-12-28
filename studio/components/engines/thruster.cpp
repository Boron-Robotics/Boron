#include "studio/components/engines/looks.h"
#include "studio/view/particles.h"

#include <cmath>

namespace boron::studio::engines {

namespace {

namespace tk = ui::tokens;
using core::operator*;

// A nozzle that opens to the back: it pushes forward.
void Draw(const Pen& pen, const glm::mat4& at, float size, const glm::vec4& color) {
    pen.renderer.Mesh(pen.cone, ScaleBy(AlongX(glm::translate(at, {-size, 0, 0})), glm::vec3(0.7f, 0.7f, 1.6f) * size), Darker(color));
    pen.Tube(at, size, 0.1f, 0.42f, 0.5f, color);
}

// The air it blows out, the other way than it pushes.
void Blow(const Pen& pen, const EngineScene& scene, float power, double seconds) {
    const auto& [p, parts, m, size] = scene;
    const glm::mat4 at = ToGlm(m.pose);
    const float out = power > 0 ? -1.0f : 1.0f;
    const Ray ray{glm::vec3(at * glm::vec4(out * size, 0, 0, 1)), glm::vec3(at * glm::vec4(out, 0, 0, 0))};
    // What it sits on may cover the nozzle itself, which is not in the way.
    const core::RobotPart* own = core::OwningPart(p, m.id);
    bool around = false;
    for (size_t i = 0; i < p.parts.size() && i < parts.size() && !around; ++i) {
        const float hit = RaycastPart(p, i, parts[i], ray, nullptr).distance;
        around = hit >= 0 && hit < 6 * size && (&p.parts[i] != own || hit > 0.5f * size);
    }
    for (const particles::Particle& ball : particles::BlownAir(power, seconds, around)) {
        pen.renderer.Translucent(pen.sphere, ScaleBy(glm::translate(at, {ball.at * size, 0, 0}), glm::vec3(ball.radius * size)), Rgba(tk::TextPrimary, ball.alpha));
    }
}

void Guide(const Pen& pen, const EngineScene& scene, float) { Blow(pen, scene, MostPower(scene.p.engines[scene.mount.index]), ImGui::GetTime()); }

// An arrow for its push, 1 m long at full power, and its air.
void Running(const Pen& pen, const EngineScene& scene, float power, double seconds) {
    if (std::abs(power) < 0.01f) return;
    const glm::vec3 from = ToGlm(scene.mount.pose.pos), dir = ToGlm(scene.mount.pose.rot * core::Vec3{1, 0, 0});
    pen.Arrow(from, from + dir * power, Rgba(tk::Warning));
    Blow(pen, scene, power, seconds);
}

}  // namespace

constinit const EngineLook kThruster = {
    .kind = core::EngineKind::Thruster,
    .icon = ui::AssetIcon::Thruster,
    .asset = "Thruster_Engine",
    .part = "field.pushes",
    .max_force = "field.max_force",
    .force = "live.force",
    .force_history = "live.force_history",
    .hold = "blueprint.fixed_power",
    .draw = Draw,
    .guide = Guide,
    .running = Running,
};

}  // namespace boron::studio::engines
