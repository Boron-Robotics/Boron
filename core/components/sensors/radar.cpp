#include "core/components/sensors/sensors.h"

// Like a ray fan, and for each ray how fast what it sees comes closer.
namespace boron::core::sensors {

namespace {

void Write(const SensorMount& s, const SensorReading& reading, std::span<float> out) {
    for (size_t r = 0; 2 * r + 1 < out.size(); ++r) {
        const bool known = r < reading.rays.size();
        out[2 * r] = known ? reading.rays[r].distance / RangeOf(s) : 1.0f;
        out[2 * r + 1] = known ? reading.rays[r].closing : 0.0f;
    }
}

}  // namespace

constinit const SensorSpec kRadar = {
    .kind = SensorKind::DopplerRadar,
    .saved = "DopplerRadar",
    .new_name = "Doppler_Radar",
    .name = "kind.radar.name",
    .a = "kind.radar.a",
    .measures_speed = true,
    .start = [](SensorMount& s) {
        s.num_rays = 8;
        s.fov_deg = 60;
        s.min_range = 0.6f;
        s.max_range = 35;
    },
    .settings = RaySettings,
    .rays = FanRays,
    .shape = [](const SensorMount& s) -> std::vector<int> { return {RayCount(s), 2}; },
    .write = Write,
    .meaning = [](const ProjectData&, const SensorMount&) {
        return std::string("Per ray, from the right to the left: distance divided by max_range (1 = nothing in range), then closing speed in m/s");
    },
};

}  // namespace boron::core::sensors
