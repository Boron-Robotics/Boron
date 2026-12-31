#include "core/components/sensors/sensors.h"

#include "core/settings/setting_names.h"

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

constexpr SensorPreset kPresets[] = {
    // Like an HC-SR04. Its delay is the way of the sound, there and back.
    {.name = "sensor_preset.small_sonar", .max_range = 4, .min_range = 0.02f, .update_hz = 16, .fov_deg = 15, .noise_std = 0.003f, .dropout = 0.02f,
     .errors = {.noise_growth = 0.2f, .fixed_error = 0.02f, .step = 0.003f, .delay_ms = 25, .needs_echo = true}},
    // Like an LV-MaxSonar-EZ: one inch per step.
    {.name = "sensor_preset.long_sonar", .max_range = 6.45f, .min_range = 0.15f, .update_hz = 20, .fov_deg = 30, .noise_std = 0.01f, .dropout = 0.02f,
     .errors = {.noise_growth = 0.2f, .fixed_error = 0.03f, .step = 0.0254f, .delay_ms = 45, .needs_echo = true}},
};

// It hears the first echo that is loud enough. The less of its cone something fills, the closer it has to be.
void Choose(const SensorMount& s, std::span<Echo> echoes, size_t) {
    constexpr float kTogether = 0.15f;  // m, that reach it as one echo
    if (!s.errors.needs_echo || echoes.empty()) return;
    float from = 0;
    while (true) {
        size_t first = echoes.size(), together = 0;
        for (size_t i = 0; i < echoes.size(); ++i) {
            if (echoes[i].heard && echoes[i].distance >= from && (first == echoes.size() || echoes[i].distance < echoes[first].distance)) first = i;
        }
        const bool any = first < echoes.size();
        const float nearest = any ? echoes[first].distance : 0;
        if (any) for (const Echo& e : echoes) together += e.heard && e.distance >= nearest && e.distance <= nearest + kTogether;
        const bool loud = any && nearest <= s.max_range * std::sqrt(static_cast<float>(together) / static_cast<float>(echoes.size()));
        if (any && !loud) {
            from = std::nextafter(nearest + kTogether, 1e9f);
            continue;
        }
        for (size_t i = 0; i < echoes.size(); ++i) echoes[i].heard = loud && i == first;
        return;
    }
}

std::vector<Setting> Settings(const ProjectData& p, SensorMount& s) {
    auto out = RaySettings(p, s);
    out.push_back({.name = setting::kNeedsEcho, .value = &s.errors.needs_echo});
    return out;
}

}  // namespace

constinit const SensorSpec kSonar = {
    .kind = SensorKind::ConeSonar,
    .saved = "ConeSonar",
    .new_name = "ConeSonar",
    .name = "kind.sonar.name",
    .a = "kind.sonar.a",
    .has_beam = false,
    .wave = Wave::Sound,
    .presets = kPresets,
    .settings = Settings,
    .rays = ConeRays,
    .choose = Choose,
    .shape = [](const SensorMount&) -> std::vector<int> { return {1}; },
    .write = WriteNearest,
    .meaning = [](const ProjectData&, const SensorMount&) { return std::string(kDistanceMeaning); },
};

}  // namespace boron::core::sensors
