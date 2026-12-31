#include "studio/components/sensors/looks.h"

#include "core/settings/setting_names.h"
#include "core/text.h"

namespace boron::studio {

namespace {

constexpr const SensorLook* kAll[] = {&sensors::kRayFan, &sensors::kSonar, &sensors::kRadar, &sensors::kAltimeter, &sensors::kDepthGrid, &sensors::kTracker, &sensors::kAccelerometer};

}  // namespace

const SensorLook& LookOf(core::SensorKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const SensorLook* const> AllSensorLooks() { return kAll; }

namespace sensors {

using namespace ui;
using core::Say;
using core::Word;

bool RayRows(const Editor& ed, SettingRows& rows, const core::SensorMount& s) {
    bool c = rows.Row(core::setting::kRays);
    if (s.num_rays > kEditRays && ed.mode == StudioMode::Edit) Paragraph(TextVariant::Label, TextTone::Disabled, Say("mount.fewer_rays", {{"shown", kEditRays}, {"count", s.num_rays}}));
    c |= rows.Row(core::setting::kFieldOfView);
    return c;
}

void RaysHit(const core::SensorReading& now, size_t hits) { PropertyValue(Word("live.rays_hit"), Say("common.of", {{"now", hits}, {"all", now.rays.size()}})); }

void FanGuide(const Pen& pen, const SensorScene& scene) {
    const auto& [s, mount, seen] = scene;
    const glm::vec3 at = ToGlm(mount.pose.pos);
    for (size_t i = 0; i + 1 < seen.rays.size(); ++i) {
        const auto& a = seen.rays[i];
        const auto& b = seen.rays[i + 1];
        pen.Line(at + ToGlm(a.dir) * a.distance, at + ToGlm(b.dir) * b.distance, RimColor());
        if (s.min_range > 0) pen.Line(at + ToGlm(a.dir) * s.min_range, at + ToGlm(b.dir) * s.min_range, BlindColor());
    }
}

}  // namespace sensors

}  // namespace boron::studio
