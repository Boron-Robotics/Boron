#include "core/settings/setting_names.h"
#include "studio/components/sensors/looks.h"
#include "core/units.h"
#include "studio/amount.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace boron::studio::sensors {

namespace {

using namespace ui;

bool Rows(const Editor& ed, SettingRows& rows, const core::SensorMount& s) {
    const bool c = RayRows(ed, rows, s);
    return rows.Row(core::setting::kSpins) || c;
}

void Reading(const core::SensorMount& s, const core::SensorReading& now, size_t hits) {
    RaysHit(now, hits);
    std::vector<ScopePoint> points;
    const auto dirs = core::SensorRays(s);
    for (size_t i = 0; i < std::min(dirs.size(), now.rays.size()); ++i) {
        points.push_back({std::atan2(dirs[i][1], dirs[i][0]), now.rays[i].distance / s.max_range, tokens::NodeInputsPin, now.rays[i].hit});
    }
    Gap(tokens::SpaceXs);
    PolarScope("##scope", points, Amount(s.max_range, core::unit::kMetres, 0));
}

}  // namespace

constinit const SensorLook kRayFan = {
    .kind = core::SensorKind::RayFan,
    .icon = AssetIcon::RayFan,
    .asset = "RayFan_LiDAR",
    .menu = "asset.ray_fan",
    .choice = "sensor_kind.ray_fan",
    .rows = Rows,
    .reading = Reading,
    .guide = FanGuide,
};

}  // namespace boron::studio::sensors
