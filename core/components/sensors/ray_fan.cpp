#include "core/components/sensors/sensors.h"

// Distances side by side, like a flat LiDAR.
namespace boron::core::sensors {

constinit const SensorSpec kRayFan = {
    .kind = SensorKind::RayFan,
    .saved = "RayFan",
    .new_name = "RayFan",
    .name = "kind.ray_fan.name",
    .a = "kind.ray_fan.a",
    .settings = RaySettings,
    .rays = FanRays,
    .shape = [](const SensorMount& s) -> std::vector<int> { return {RayCount(s)}; },
    .write = WriteDistances,
    .meaning = [](const ProjectData&, const SensorMount&) { return std::string(kDistanceMeaning) + ". One value per ray, from the right to the left"; },
};

}  // namespace boron::core::sensors
