#include "core/components/sensors/sensors.h"

// One distance, straight ahead. A new one looks down.
namespace boron::core::sensors {

constinit const SensorSpec kAltimeter = {
    .kind = SensorKind::Altimeter,
    .saved = "Altimeter",
    .new_name = "Altimeter",
    .name = "kind.altimeter.name",
    .a = "kind.altimeter.a",
    .has_view = false,
    .start = [](SensorMount& s) {
        s.num_rays = 1;
        s.rot_deg = {0, 90, 0};
    },
    .rays = [](const SensorMount&) -> std::vector<Vec3> { return {{1, 0, 0}}; },
    .shape = [](const SensorMount&) -> std::vector<int> { return {1}; },
    .write = WriteNearest,
    .meaning = [](const ProjectData&, const SensorMount&) { return std::string(kDistanceMeaning); },
};

}  // namespace boron::core::sensors
