#include "core/components/sensors/sensors.h"

#include "core/numbers.h"
#include "core/settings/setting_names.h"
#include "core/text.h"
#include "core/units.h"

#include <algorithm>
#include <cmath>

// Like a small depth camera: a distance for every cell of a grid.
namespace boron::core {

std::array<uint32_t, 2> GridOf(const SensorMount& s) { return {std::clamp(s.num_rays, 1u, kMaxGridSide), std::clamp(s.rows, 1u, kMaxGridSide)}; }

float StretchOf(const SensorMount& s, float ahead) {
    if (!s.straight_ahead || !SpecOf(s.kind).is_grid) return 1;
    return ahead > 0.1f ? 1 / ahead : 0;
}

namespace sensors {

namespace {

// Every row from the right to the left, from the top row down.
std::vector<Vec3> GridRays(const SensorMount& s) {
    const auto [columns, rows] = GridOf(s);
    const float fov = std::clamp(s.fov_deg, 0.0f, 360.0f) * kDegToRad, up = std::clamp(s.fov_up_deg, 0.0f, 180.0f) * kDegToRad;
    const auto at = [](uint32_t i, uint32_t count, float angle) { return count == 1 ? 0.0f : angle * (static_cast<float>(i) / static_cast<float>(count - 1) - 0.5f); };
    std::vector<Vec3> out;
    for (uint32_t r = 0; r < rows; ++r) {
        const float pitch = -at(r, rows, up);
        for (uint32_t c = 0; c < columns; ++c) {
            const float yaw = at(c, columns, fov);
            out.push_back({std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)});
        }
    }
    return out;
}

void Usual(const ProjectData&, SensorMount& s) {
    s.num_rays = s.rows = 8;
}

constexpr SensorPreset kPresets[] = {
    // Like a RealSense D435, reduced to a few cells: at 2 m about 1.5 cm of noise. Made for the sun.
    {.name = "sensor_preset.depth_camera", .max_range = 10, .min_range = 0.28f, .update_hz = 30, .fov_deg = 87, .fov_up_deg = 58, .noise_std = 0.002f, .dropout = 0.01f,
     .errors = {.beam_deg = 3, .noise_growth = 1, .fixed_error = 0.01f, .step = 0.001f, .delay_ms = 40, .lost_edges = 0.5f}, .straight_ahead = true},
    // Like a VL53L5CX: within 5 %, 3.5 m in the dark and 1.1 m at 5 klux.
    {.name = "sensor_preset.depth_chip", .max_range = 3.5f, .min_range = 0.02f, .update_hz = 15, .fov_deg = 45, .fov_up_deg = 45, .noise_std = 0.004f, .dropout = 0.02f,
     .errors = {.beam_deg = 5.6f, .noise_growth = 1.7f, .fixed_error = 0.005f, .step = 0.001f, .delay_ms = 35, .sun_limit = 1.6f, .lost_edges = 0.3f}, .straight_ahead = true},
};

// Where one thing ends in front of another, a real one often cannot tell how far it is.
void Spoil(const SensorMount& s, std::span<const Echo> of_ray, std::mt19937& random, SensorReading::Ray& ray) {
    constexpr float kEdge = 1.1f;
    if (!(s.errors.lost_edges > 0) || !ray.hit) return;
    float near = s.max_range, far = 0;
    for (const Echo& e : of_ray) {
        const float at = e.heard ? e.distance : s.max_range;
        near = std::min(near, at);
        far = std::max(far, at);
    }
    if (far <= near * kEdge || std::uniform_real_distribution<float>(0, 1)(random) >= s.errors.lost_edges) return;
    ray.hit = false;
    ray.distance = s.max_range;
}

std::vector<Setting> Settings(const ProjectData&, SensorMount& s) {
    const auto [columns, rows] = GridOf(s);
    return {{.name = setting::kColumns, .value = &s.num_rays, .limits = {.min = 1, .max = kMaxGridSide}, .counts_as = columns},
            {.name = setting::kRows, .value = &s.rows, .limits = {.min = 1, .max = kMaxGridSide}, .counts_as = rows},
            ViewSetting(s, 180),
            {.name = setting::kFieldOfViewUp, .value = &s.fov_up_deg, .limits = {.min = 1, .max = 180, .slider_min = 1, .slider_max = 180, .unit = unit::kDegrees}},
            {.name = setting::kStraightAhead, .value = &s.straight_ahead},
            {.name = setting::kLostEdges, .value = &s.errors.lost_edges, .limits = {.slider_max = 1}}};
}

std::vector<std::string> Differs(const SensorMount& trained, const SensorMount& now) {
    std::vector<std::string> out;
    if (NotTheSame(trained.fov_up_deg, now.fov_up_deg)) out.push_back(Say("connect_brain.different.sensor_angle_up", {{"now", ShortNumber(now.fov_up_deg)}, {"trained", ShortNumber(trained.fov_up_deg)}}));
    if (GridOf(trained) != GridOf(now)) out.push_back(Say("connect_brain.different.sensor_grid"));
    if (trained.straight_ahead != now.straight_ahead) out.push_back(Say(now.straight_ahead ? "connect_brain.different.now_straight" : "connect_brain.different.now_along"));
    return out;
}

}  // namespace

constinit const SensorSpec kDepthGrid = {
    .kind = SensorKind::DepthGrid,
    .saved = "DepthGrid",
    .new_name = "Depth_Grid",
    .name = "kind.depth_grid.name",
    .a = "kind.depth_grid.a",
    .is_grid = true,
    .presets = kPresets,
    .usual = Usual,
    .settings = Settings,
    .rays = GridRays,
    .spoil = Spoil,
    .shape = [](const SensorMount& s) -> std::vector<int> { return {static_cast<int>(GridOf(s)[1]), static_cast<int>(GridOf(s)[0])}; },
    .write = WriteDistances,
    .meaning = [](const ProjectData&, const SensorMount&) {
        return std::string("A grid of distances, each divided by max_range (1 = nothing in range). Row by row from the top one down, each from the right to the left");
    },
    .differs = Differs,
};

}  // namespace sensors

}  // namespace boron::core
