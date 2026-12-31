#include "studio/components/sensors/looks.h"

#include "core/settings/setting_names.h"

#include <algorithm>
#include <cmath>

namespace boron::studio::sensors {

namespace {

bool Rows(const Editor& ed, SettingRows& rows, const core::SensorMount& s) {
    const bool c = RayRows(ed, rows, s);
    return rows.Row(core::setting::kNeedsEcho) || c;
}

// The rim of its cone, and of its blind zone.
void Guide(const Pen& pen, const SensorScene& scene) {
    const core::SensorMount& s = scene.sensor;
    const glm::mat4 frame = ToGlm(scene.mount.pose);
    const float half = glm::radians(std::clamp(s.fov_deg, 0.0f, 360.0f)) * 0.5f;
    for (const float range : {s.min_range, s.max_range}) {
        for (int i = 0; range > 0 && i < 48; ++i) {
            const auto on = [&](int k) {
                const float around = glm::two_pi<float>() * static_cast<float>(k) / 48;
                return glm::vec3(frame * glm::vec4(range * glm::vec3(std::cos(half), std::sin(half) * std::cos(around), std::sin(half) * std::sin(around)), 1));
            };
            pen.Line(on(i), on(i + 1), range == s.max_range ? RimColor() : BlindColor());
        }
    }
}

}  // namespace

constinit const SensorLook kSonar = {
    .kind = core::SensorKind::ConeSonar,
    .icon = ui::AssetIcon::Sonar,
    .asset = "Cone_Sonar",
    .menu = "asset.sonar",
    .choice = "sensor_kind.sonar",
    .rows = Rows,
    .guide = Guide,
};

}  // namespace boron::studio::sensors
