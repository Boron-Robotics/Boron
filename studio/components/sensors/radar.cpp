#include "core/settings/setting_names.h"
#include "studio/components/sensors/looks.h"
#include "core/text.h"
#include "core/units.h"
#include "studio/amount.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace boron::studio::sensors {

namespace {

using namespace ui;
using core::Word;

bool Rows(const Editor& ed, SettingRows& rows, const core::SensorMount& s) {
    bool c = RayRows(ed, rows, s);
    for (const char* name : {core::setting::kSpeedLimit, core::setting::kSpeedNoise, core::setting::kGhosts}) c |= rows.Row(name);
    return c;
}

// Like a ray fan, in the color of the speed.
void Reading(const core::SensorMount& s, const core::SensorReading& now, size_t hits) {
    RaysHit(now, hits);
    float fastest = 0;
    for (const auto& ray : now.rays) if (std::abs(ray.closing) > std::abs(fastest)) fastest = ray.closing;
    PropertyValue(fastest < 0 ? Word("live.fastest_away") : Word("live.fastest_closer"), Amount(std::abs(fastest), core::unit::kMetresPerSecond));
    std::vector<ScopePoint> points;
    const auto dirs = core::SensorRays(s);
    for (size_t i = 0; i < std::min(dirs.size(), now.rays.size()); ++i) {
        const auto& ray = now.rays[i];
        const ImVec4 color = std::abs(ray.closing) < 0.1f ? tokens::NodeInputsPin : ray.closing > 0 ? tokens::Danger : tokens::AccentHover;
        points.push_back({std::atan2(dirs[i][1], dirs[i][0]), ray.distance / s.max_range, color, ray.hit});
    }
    Gap(tokens::SpaceXs);
    PolarScope("##scope", points, Amount(s.max_range, core::unit::kMetres, 0));
    Text(TextVariant::Label, TextTone::Disabled, Word("live.radar_colors"));
}

}  // namespace

constinit const SensorLook kRadar = {
    .kind = core::SensorKind::DopplerRadar,
    .icon = AssetIcon::Radar,
    .asset = "Doppler_Radar",
    .menu = "asset.radar",
    .choice = "sensor_kind.radar",
    .rows = Rows,
    .reading = Reading,
    .guide = FanGuide,
};

}  // namespace boron::studio::sensors
