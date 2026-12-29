#include "core/components/sensors/sensors.h"

#include "core/graph.h"

#include <algorithm>
#include <cmath>

namespace boron::core {

namespace {

constexpr const SensorSpec* kAll[] = {&sensors::kRayFan, &sensors::kSonar, &sensors::kRadar, &sensors::kAltimeter, &sensors::kDepthGrid, &sensors::kTracker};

}  // namespace

const SensorSpec& SpecOf(SensorKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const SensorSpec* const> AllSensorSpecs() { return kAll; }

namespace sensors {

std::vector<Vec3> FanRays(const SensorMount& s) {
    const uint32_t n = std::clamp(s.num_rays, 1u, kMaxRays);
    if (n == 1) return {{1, 0, 0}};
    const float fov = std::clamp(s.fov_deg, 0.0f, 360.0f) * kDegToRad;
    // Over a full circle the last ray must not land on the first.
    const bool circle = fov > 359.9f * kDegToRad;
    const float step = fov / static_cast<float>(circle ? n : n - 1);
    std::vector<Vec3> out;
    for (uint32_t i = 0; i < n; ++i) {
        const float a = -0.5f * fov + step * static_cast<float>(i);
        out.push_back({std::cos(a), std::sin(a), 0});
    }
    return out;
}

Setting ViewSetting(SensorMount& s, double slider_max) {
    return {.name = "field.field_of_view", .value = &s.fov_deg, .limits = {.min = 1, .max = 360, .slider_min = 1, .slider_max = slider_max, .unit = "deg"}};
}

std::vector<Setting> RaySettings(const ProjectData&, SensorMount& s) {
    return {{.name = "field.rays", .value = &s.num_rays, .limits = {.min = 1, .max = kMaxRays}}, ViewSetting(s, 360)};
}

int RayCount(const SensorMount& s) { return static_cast<int>(std::clamp<uint32_t>(s.num_rays, 1, kMaxSignalValues)); }

void WriteDistances(const SensorMount& s, const SensorReading& reading, std::span<float> out) {
    for (size_t r = 0; r < out.size(); ++r) out[r] = r < reading.rays.size() ? reading.rays[r].distance / RangeOf(s) : 1.0f;
}

void WriteNearest(const SensorMount& s, const SensorReading& reading, std::span<float> out) { out[0] = reading.nearest / RangeOf(s); }

}  // namespace sensors

}  // namespace boron::core
