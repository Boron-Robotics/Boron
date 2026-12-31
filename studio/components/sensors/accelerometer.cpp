#include "core/units.h"
#include "studio/components/sensors/looks.h"
#include "core/text.h"
#include "studio/amount.h"

namespace boron::studio::sensors {

namespace {

using namespace ui;
using core::Word;

bool Rows(const Editor&, SettingRows&, const core::SensorMount&) {
    Paragraph(TextVariant::Label, TextTone::Disabled, Word("inspector.accelerometer"));
    return false;
}

void Reading(const core::SensorMount&, const core::SensorReading& now, size_t) {
    PropertyValue(Word("live.felt_ahead"), Amount(now.felt[0], core::unit::kAcceleration));
    PropertyValue(Word("live.felt_left"), Amount(now.felt[1], core::unit::kAcceleration));
    PropertyValue(Word("live.felt_up"), Amount(now.felt[2], core::unit::kAcceleration));
}

}  // namespace

constinit const SensorLook kAccelerometer = {
    .kind = core::SensorKind::Accelerometer,
    .icon = AssetIcon::Accelerometer,
    .asset = "Accelerometer",
    .menu = "kind.accelerometer.name",
    .choice = "sensor_kind.accelerometer",
    .nearest = "live.felt",
    .history = "live.felt_history",
    .rows = Rows,
    .reading = Reading,
};

}  // namespace boron::studio::sensors
