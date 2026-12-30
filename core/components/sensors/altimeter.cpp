#include "core/components/sensors/sensors.h"

// One distance, straight ahead. A new one looks down.
namespace boron::core::sensors {

namespace {

constexpr SensorPreset kPresets[] = {
    // Like a TFmini-S: within 6 cm, from 6 m on within 1 %.
    {.name = "sensor_preset.small_laser", .max_range = 12, .min_range = 0.1f, .update_hz = 100, .noise_std = 0.012f, .dropout = 0.005f,
     .errors = {.beam_deg = 2, .noise_growth = 0.2f, .fixed_error = 0.025f, .step = 0.01f, .delay_ms = 10, .sun_limit = 70}},
    // Like a TF02-Pro: within 5 cm, from 5 m on within 1 %.
    {.name = "sensor_preset.long_laser", .max_range = 40, .min_range = 0.1f, .update_hz = 100, .noise_std = 0.01f, .dropout = 0.005f,
     .errors = {.beam_deg = 3, .noise_growth = 0.25f, .fixed_error = 0.02f, .step = 0.01f, .delay_ms = 10, .sun_limit = 100}},
};

}  // namespace

constinit const SensorSpec kAltimeter = {
    .kind = SensorKind::Altimeter,
    .saved = "Altimeter",
    .new_name = "Altimeter",
    .name = "kind.altimeter.name",
    .a = "kind.altimeter.a",
    .has_view = false,
    .presets = kPresets,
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
