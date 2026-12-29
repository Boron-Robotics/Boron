#include "core/components/sensors/sensors.h"

#include <algorithm>
#include <cmath>

// The nearest distance in a cone.
namespace boron::core::sensors {

namespace {

// Evenly spread over the cone, starting at its middle.
std::vector<Vec3> ConeRays(const SensorMount& s) {
    const uint32_t n = std::clamp(s.num_rays, 1u, kMaxRays);
    if (n == 1) return {{1, 0, 0}};
    const float fov = std::clamp(s.fov_deg, 0.0f, 360.0f) * kDegToRad;
    std::vector<Vec3> out;
    for (uint32_t i = 0; i < n; ++i) {
        const float off = 0.5f * fov * std::sqrt(static_cast<float>(i) / static_cast<float>(n - 1));
        const float around = 2.39996323f * static_cast<float>(i);
        out.push_back({std::cos(off), std::sin(off) * std::cos(around), std::sin(off) * std::sin(around)});
    }
    return out;
}

}  // namespace

constinit const SensorSpec kSonar = {
    .kind = SensorKind::ConeSonar,
    .saved = "ConeSonar",
    .new_name = "ConeSonar",
    .name = "kind.sonar.name",
    .a = "kind.sonar.a",
    .start = [](SensorMount& s) {
        s.fov_deg = 30;
        s.max_range = 10;
    },
    .settings = RaySettings,
    .rays = ConeRays,
    .shape = [](const SensorMount&) -> std::vector<int> { return {1}; },
    .write = WriteNearest,
    .meaning = [](const ProjectData&, const SensorMount&) { return std::string(kDistanceMeaning); },
};

}  // namespace boron::core::sensors
