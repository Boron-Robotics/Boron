#include "core/components/sensors/sensors.h"

#include "core/graph.h"
#include "core/settings/setting_names.h"
#include "core/units.h"

#include <algorithm>
#include <cmath>

namespace boron::core {

namespace {

constexpr const SensorSpec* kAll[] = {&sensors::kRayFan, &sensors::kSonar, &sensors::kRadar, &sensors::kAltimeter, &sensors::kDepthGrid, &sensors::kTracker, &sensors::kAccelerometer};

}  // namespace

const SensorSpec& SpecOf(SensorKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const SensorSpec* const> AllSensorSpecs() { return kAll; }

constinit const SensorPreset kPerfect = {.name = "sensor_preset.perfect"};

namespace {

bool SameErrors(const SensorMount& s, const SensorPreset& preset) { return s.noise_std == preset.noise_std && s.dropout == preset.dropout && s.errors == preset.errors; }

void SetErrors(SensorMount& s, const SensorPreset& preset) {
    s.noise_std = preset.noise_std;
    s.dropout = preset.dropout;
    s.errors = preset.errors;
}

}  // namespace

void ApplyPreset(SensorMount& s, const SensorPreset& preset) {
    SetErrors(s, preset);
    if (preset.max_range > 0) {
        s.max_range = preset.max_range;
        s.min_range = preset.min_range;
    }
    if (preset.update_hz > 0) s.update_hz = preset.update_hz;
    if (preset.fov_deg > 0) s.fov_deg = preset.fov_deg;
    if (preset.fov_up_deg > 0) s.fov_up_deg = preset.fov_up_deg;
    if (preset.straight_ahead) s.straight_ahead = true;
}

void ApplyPreset(SensorMount& s, std::string_view name) {
    for (const auto& preset : SpecOf(s.kind).presets) if (name == preset.name) ApplyPreset(s, preset);
}

const SensorPreset* PresetOf(const SensorMount& s) {
    for (const auto& preset : SpecOf(s.kind).presets) {
        SensorMount like = s;
        ApplyPreset(like, preset);
        if (SameErrors(s, preset) && like.max_range == s.max_range && like.min_range == s.min_range && like.update_hz == s.update_hz && like.fov_deg == s.fov_deg &&
            like.fov_up_deg == s.fov_up_deg && like.straight_ahead == s.straight_ahead) return &preset;
    }
    return IsPerfect(s) ? &kPerfect : nullptr;
}

bool IsPerfect(const SensorMount& s) { return SameErrors(s, kPerfect); }

void MakeRealistic(SensorMount& s) { SetErrors(s, SpecOf(s.kind).presets.front()); }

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
    return {.name = setting::kFieldOfView, .value = &s.fov_deg, .limits = {.min = 1, .max = 360, .slider_min = 1, .slider_max = slider_max, .unit = unit::kDegrees}};
}

std::vector<Setting> RaySettings(const ProjectData&, SensorMount& s) {
    return {{.name = setting::kRays, .value = &s.num_rays, .limits = {.min = 1, .max = kMaxRays}}, ViewSetting(s, 360)};
}

int RayCount(const SensorMount& s) { return static_cast<int>(std::clamp<uint32_t>(s.num_rays, 1, kMaxSignalValues)); }

void WriteDistances(const SensorMount& s, const SensorReading& reading, std::span<float> out) {
    for (size_t r = 0; r < out.size(); ++r) out[r] = r < reading.rays.size() ? reading.rays[r].distance / RangeOf(s) : 1.0f;
}

void WriteNearest(const SensorMount& s, const SensorReading& reading, std::span<float> out) { out[0] = reading.nearest / RangeOf(s); }

}  // namespace sensors

}  // namespace boron::core
