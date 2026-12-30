#pragma once

#include "core/components/sensor_kinds.h"

// The descriptions of all kinds, and what several of them share. Only for the files of the sensors.
namespace boron::core::sensors {

extern const SensorSpec kRayFan, kSonar, kRadar, kAltimeter, kDepthGrid, kTracker, kAccelerometer;

inline constexpr uint32_t kMaxRays = 1024;

// Side by side over its field of view, from the right to the left.
std::vector<Vec3> FanRays(const SensorMount& s);
// How many values one per ray are.
int RayCount(const SensorMount& s);
// The distance of every ray as a share of the range.
void WriteDistances(const SensorMount& s, const SensorReading& reading, std::span<float> out);
// Only the nearest one.
void WriteNearest(const SensorMount& s, const SensorReading& reading, std::span<float> out);
// How many rays, and over which angle.
std::vector<Setting> RaySettings(const ProjectData& p, SensorMount& s);
Setting ViewSetting(SensorMount& s, double slider_max);
inline float RangeOf(const SensorMount& s) { return s.max_range > 1e-6f ? s.max_range : 1e-6f; }

inline constexpr const char* kDistanceMeaning = "Distance divided by max_range. 1 = nothing in range";

}  // namespace boron::core::sensors
