#pragma once

#include "core/math3d.h"
#include "core/scene_ops.h"
#include "core/settings/setting.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Every kind of sensor has one description, in its own file in core/components/sensors/. Everything in `core/` asks it
// instead of checking for a kind by name. How a sensor looks and what its Inspector shows is in studio/components/sensors/.
//
// To add one: its kind at the end of SensorKind, a file here and one there, and a line in each of the two lists
// (sensor_kinds.cpp and sensor_looks.cpp). A test tells what is missing.
namespace boron::core {

struct SensorReading {
    struct Ray {
        Vec3 dir;             // in the world
        float distance = 0;   // what the sensor reports, with noise; max range when it sees nothing
        float closing = 0;    // of one that measures speed: speed towards the sensor, m/s
        bool hit = false;
    };
    Vec3 origin;
    std::vector<Ray> rays;    // in the order of SensorRays(); one, to its target, of a sensor that follows something
    float nearest = 0;        // m
    Vec3 toward = {0, 0, 0};  // of one that follows something: where that is, seen from the sensor. 0 when it is not seen
};

struct SensorSpec {
    SensorKind kind;
    const char* saved;     // in project files, so it never changes
    const char* new_name;  // of a new one
    const char* name;      // the key of its text, "Sonar"
    const char* a;         // the same with its article, "a Sonar"

    // What it can do.
    bool follows = false;         // measures the way to one chosen thing (`target_id`), which nothing blocks
    bool measures_speed = false;  // also how fast what it sees comes closer
    bool is_grid = false;         // rays in columns and rows, see GridOf()
    bool has_view = true;         // whether its field of view does anything

    // What a new one starts with, besides the usual values of SensorMount. May be null.
    void (*start)(SensorMount&) = nullptr;
    // What it needs in any case, so also when another sensor becomes one. May be null.
    void (*usual)(const ProjectData&, SensorMount&) = nullptr;
    // Its own settings, besides those that every sensor has. May be null.
    std::vector<Setting> (*settings)(const ProjectData&, SensorMount&) = nullptr;
    // Where it looks, in its own frame, where ahead is +X.
    std::vector<Vec3> (*rays)(const SensorMount&);
    // What the network reads: the shape of its values, the values, and what they mean, for an exported brain.
    // Changing these makes brains that were trained with the old ones useless.
    std::vector<int> (*shape)(const SensorMount&);
    void (*write)(const SensorMount&, const SensorReading&, std::span<float> out);
    std::string (*meaning)(const ProjectData&, const SensorMount&);
};

const SensorSpec& SpecOf(SensorKind kind);
// In the order of SensorKind.
std::span<const SensorSpec* const> AllSensorSpecs();

inline std::vector<Vec3> SensorRays(const SensorMount& s) { return SpecOf(s.kind).rays(s); }

// ---- Of a grid ----
// Its columns and rows, within what it can have.
inline constexpr uint32_t kMaxGridSide = 32;
std::array<uint32_t, 2> GridOf(const SensorMount& s);

// ---- Of one that follows something ----
// The object or trigger it follows, if that is there. Nothing while none is chosen.
std::optional<EntityRef> TargetOf(const ProjectData& p, const SensorMount& s);
bool FollowsNext(const SensorMount& s);                      // it follows kNextObject, which TargetOf() does not know
bool HasTarget(const ProjectData& p, const SensorMount& s);  // whether there is anything for it to follow
// What it reads at `at` when its target is at `target`, without noise.
SensorReading TrackerReading(const SensorMount& s, const Rigid& at, const std::optional<Vec3>& target);

}  // namespace boron::core
