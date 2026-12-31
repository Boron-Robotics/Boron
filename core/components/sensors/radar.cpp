#include "core/components/sensors/sensors.h"

#include "core/settings/setting_names.h"
#include "core/units.h"

#include <cmath>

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

constexpr SensorPreset kPresets[] = {
    // Like an IWR6843 board. How wide its rays are is from the makers' forum, how often it sees ghosts is an estimate.
    {.name = "sensor_preset.small_radar", .max_range = 12.8f, .min_range = 0.3f, .update_hz = 10, .fov_deg = 120, .noise_std = 0.03f, .dropout = 0.05f,
     .errors = {.beam_deg = 15, .fixed_error = 0.03f, .step = 0.125f, .delay_ms = 50, .speed_limit = 4.8f, .speed_noise = 0.05f, .ghosts = 0.01f}},
};

void Spoil(const SensorMount& s, std::span<const Echo>, std::mt19937& random, SensorReading::Ray& ray) {
    std::uniform_real_distribution<float> chance(0, 1);
    const SensorErrors& e = s.errors;
    if (e.ghosts > 0 && chance(random) < e.ghosts) {
        // An echo that took a longer way. In front of something real it counts instead.
        const float at = std::lerp(s.min_range, s.max_range, chance(random));
        if (!ray.hit || at < ray.distance) {
            ray.distance = at;
            ray.hit = true;
        }
    }
    if (!ray.hit) return;
    if (e.speed_noise > 0) ray.closing += e.speed_noise * std::normal_distribution<float>(0, 1)(random);
    // It cannot tell a speed from one that is twice the limit higher or lower.
    if (e.speed_limit > 0) ray.closing = std::remainder(ray.closing, 2 * e.speed_limit);
}

std::vector<Setting> Settings(const ProjectData& p, SensorMount& s) {
    auto out = RaySettings(p, s);
    out.push_back({.name = setting::kSpeedLimit, .value = &s.errors.speed_limit, .limits = {.max = 200, .slider_max = 20, .unit = unit::kMetresPerSecond}});
    out.push_back({.name = setting::kSpeedNoise, .value = &s.errors.speed_noise, .limits = {.max = 10, .slider_max = 0.5, .unit = unit::kMetresPerSecond}});
    out.push_back({.name = setting::kGhosts, .value = &s.errors.ghosts, .limits = {.slider_max = 0.2}});
    return out;
}

}  // namespace

constinit const SensorSpec kRadar = {
    .kind = SensorKind::DopplerRadar,
    .saved = "DopplerRadar",
    .new_name = "Doppler_Radar",
    .name = "kind.radar.name",
    .a = "kind.radar.a",
    .measures_speed = true,
    .wave = Wave::Radio,
    .presets = kPresets,
    .start = [](SensorMount& s) {
        s.num_rays = 8;
    },
    .settings = Settings,
    .rays = FanRays,
    .spoil = Spoil,
    .shape = [](const SensorMount& s) -> std::vector<int> { return {RayCount(s), 2}; },
    .write = Write,
    .meaning = [](const ProjectData&, const SensorMount&) {
        return std::string("Per ray, from the right to the left: distance divided by max_range (1 = nothing in range), then closing speed in m/s");
    },
};

}  // namespace boron::core::sensors
