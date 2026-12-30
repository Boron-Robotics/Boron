#include "core/components/sensors/sensors.h"

// How its own movement changes, together with gravity, like an ADXL345. It never knows where it is: a place worked out
// from it is metres off within seconds.
namespace boron::core::sensors {

namespace {

// ADXL345 at 100 readings per second: 4 mg per step, about one step of noise, up to 40 mg off.
constexpr SensorPreset kPresets[] = {
    {.name = "sensor_preset.small_accelerometer", .max_range = 16, .update_hz = 100, .noise_std = 0.04f, .errors = {.fixed_error = 0.4f, .step = 0.038f, .delay_ms = 5}},
};

void Write(const SensorMount&, const SensorReading& reading, std::span<float> out) {
    for (size_t i = 0; i < 3; ++i) out[i] = reading.felt[i];
}

}  // namespace

constinit const SensorSpec kAccelerometer = {
    .kind = SensorKind::Accelerometer,
    .saved = "Accelerometer",
    .new_name = "Accelerometer",
    .name = "kind.accelerometer.name",
    .a = "kind.accelerometer.a",
    .feels = true,
    .has_view = false,
    .has_beam = false,
    .wave = Wave::None,
    .unit = "m/s^2",
    .presets = kPresets,
    .rays = [](const SensorMount&) -> std::vector<Vec3> { return {}; },
    .shape = [](const SensorMount&) -> std::vector<int> { return {3}; },
    .write = Write,
    .meaning = [](const ProjectData&, const SensorMount&) {
        return std::string("Acceleration along the axes of the sensor: x ahead, y left, z up. 9.81 upwards while standing still");
    },
};

}  // namespace boron::core::sensors
