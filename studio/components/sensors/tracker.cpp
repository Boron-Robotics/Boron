#include "core/settings/setting_names.h"
#include "studio/components/sensors/looks.h"
#include "core/text.h"
#include "core/units.h"
#include "studio/amount.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

namespace boron::studio::sensors {

namespace {

using namespace ui;
using core::Word;

bool TargetRow(const Editor& ed, SettingRows& rows, const core::SensorMount& s) {
    const bool changed = rows.Row(core::setting::kFollows, 150);
    if (!core::HasTarget(ed.project, s)) Text(TextVariant::Label, TextTone::Warning, Word("inspector.no_target"));
    return changed;
}

bool Rows(const Editor&, SettingRows& rows, const core::SensorMount&) {
    bool c = rows.Row(core::setting::kFieldOfView);
    c |= rows.Row(core::setting::kCanBeBlocked);
    c |= rows.Row(core::setting::kDirectionNoise);
    Paragraph(TextVariant::Label, TextTone::Disabled, Word("inspector.tracker"));
    return c;
}

void Reading(const core::SensorMount&, const core::SensorReading& now, size_t hits) {
    if (!hits) return;
    const auto degrees = [](float radians) { return radians * 180 / std::numbers::pi_v<float>; };
    const float side = degrees(std::atan2(now.toward[1], now.toward[0])), up = degrees(std::asin(std::clamp(now.toward[2], -1.0f, 1.0f)));
    PropertyValue(side < 0 ? Word("mount.right") : Word("mount.left"), Amount(std::abs(side), core::unit::kDegrees, 1));
    PropertyValue(up < 0 ? Word("mount.down") : Word("mount.up"), Amount(std::abs(up), core::unit::kDegrees, 1));
}

}  // namespace

constinit const SensorLook kTracker = {
    .kind = core::SensorKind::ObjectTracker,
    .icon = AssetIcon::Tracker,
    .asset = "Object_Tracker",
    .menu = "kind.tracker.name",
    .choice = "sensor_kind.tracker",
    .first_rows = TargetRow,
    .rows = Rows,
    .reading = Reading,
};

}  // namespace boron::studio::sensors
