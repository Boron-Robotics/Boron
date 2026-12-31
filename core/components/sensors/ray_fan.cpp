#include "core/components/sensors/sensors.h"

#include "core/settings/setting_names.h"

// Distances side by side, like a flat LiDAR.
namespace boron::core::sensors {

namespace {

constexpr SensorPreset kPresets[] = {
    // Like an RPLIDAR C1: within 3 cm. The width of its rays is an estimate.
    {.name = "sensor_preset.small_lidar", .max_range = 12, .min_range = 0.05f, .update_hz = 10, .noise_std = 0.008f, .dropout = 0.01f,
     .errors = {.beam_deg = 0.5f, .fixed_error = 0.015f, .step = 0.015f, .delay_ms = 10, .sun_limit = 40, .spins = true}},
    // Like an RPLIDAR S2: the same errors, further, and made for the sun.
    {.name = "sensor_preset.long_lidar", .max_range = 30, .min_range = 0.05f, .update_hz = 10, .noise_std = 0.008f, .dropout = 0.01f,
     .errors = {.beam_deg = 0.5f, .fixed_error = 0.015f, .step = 0.013f, .delay_ms = 10, .sun_limit = 80, .spins = true}},
};

std::vector<Setting> Settings(const ProjectData& p, SensorMount& s) {
    auto out = RaySettings(p, s);
    out.push_back({.name = setting::kSpins, .value = &s.errors.spins});
    return out;
}

}  // namespace

constinit const SensorSpec kRayFan = {
    .kind = SensorKind::RayFan,
    .saved = "RayFan",
    .new_name = "RayFan",
    .name = "kind.ray_fan.name",
    .a = "kind.ray_fan.a",
    .presets = kPresets,
    .settings = Settings,
    .rays = FanRays,
    .shape = [](const SensorMount& s) -> std::vector<int> { return {RayCount(s)}; },
    .write = WriteDistances,
    .meaning = [](const ProjectData&, const SensorMount&) { return std::string(kDistanceMeaning) + ". One value per ray, from the right to the left"; },
};

}  // namespace boron::core::sensors
