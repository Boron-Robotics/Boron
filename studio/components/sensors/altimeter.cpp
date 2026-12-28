#include "studio/components/sensors/looks.h"

namespace boron::studio::sensors {

constinit const SensorLook kAltimeter = {
    .kind = core::SensorKind::Altimeter,
    .icon = ui::AssetIcon::Altimeter,
    .asset = "Altimeter",
    .menu = "kind.altimeter.name",
    .choice = "sensor_kind.altimeter",
    .nearest = "field.height",
    .history = "live.height_history",
};

}  // namespace boron::studio::sensors
