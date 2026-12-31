#pragma once

#include "core/finish.h"
#include "core/math3d.h"
#include "core/scene_ops.h"
#include "core/settings/setting.h"
#include "core/units.h"

#include <array>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <vector>

// Every kind of sensor has one description, in its own file in core/components/sensors/. Everything in `core/` asks it
// instead of checking for a kind by name. How a sensor looks and what its Inspector shows is in studio/components/sensors/.
//
// To add one: its kind at the end of SensorKind, a file here and one there, and a line in each of the two lists
// (sensor_kinds.cpp and sensor_looks.cpp), and what the help says about it in assets/help/sensors/. A test tells what is missing.
namespace boron::core {

struct SensorReading {
    struct Ray {
        Vec3 dir;             // in the world
        float distance = 0;   // what the sensor reports, with noise; max range when it sees nothing
        float closing = 0;    // of one that measures speed: speed towards the sensor, m/s
        bool hit = false;
        float stretch = 1;    // the ray is this many times as long as `distance`, see StretchOf()
    };
    Vec3 origin;
    std::vector<Ray> rays;    // in the order of SensorRays(); one, to its target, of a sensor that follows something
    float nearest = 0;        // m
    Vec3 felt = {0, 0, 0};    // of one that feels: acceleration as seen from the sensor, m/s2. It has no rays
    Vec3 toward = {0, 0, 0};  // of one that follows something: where that is, seen from the sensor. 0 when it is not seen
};

// What one ray, or one of the thinner ones that make up a wide one, got back.
struct Echo {
    float distance = 0;   // m, without errors
    bool heard = false;   // strong enough, and not in the blind zone
};

// The values of a real sensor to start from. What is 0 here stays as it is, except for its errors.
struct SensorPreset {
    const char* name;     // the key of its text
    float max_range = 0, min_range = 0;
    uint32_t update_hz = 0;
    float fov_deg = 0, fov_up_deg = 0;
    float noise_std = 0, dropout = 0;
    SensorErrors errors = {};
    bool straight_ahead = false;  // false leaves it as it is
};

struct SensorSpec {
    SensorKind kind;
    const char* saved;     // in project files, so it never changes
    const char* new_name;  // of a new one
    const char* name;      // the key of its text, "Sonar"
    const char* a;         // the same with its article, "a Sonar"

    // What it can do.
    bool follows = false;         // measures the way to one chosen thing (`target_id`), without rays
    bool feels = false;           // measures its own movement, and nothing around it
    bool measures_speed = false;  // also how fast what it sees comes closer
    bool is_grid = false;         // rays in columns and rows, see GridOf()
    bool has_view = true;         // whether its field of view does anything
    bool has_beam = true;         // whether its rays can be wide. A sonar is one wide ray already
    Wave wave = Wave::Light;      // what it sends out
    const char* unit = "share";   // of what the network reads, for an exported brain

    // Real ones to start from. A new one is like the first.
    std::span<const SensorPreset> presets;
    // What a new one starts with, besides the usual values of SensorMount. May be null.
    void (*start)(SensorMount&) = nullptr;
    // What it needs in any case, so also when another sensor becomes one. May be null.
    void (*usual)(const ProjectData&, SensorMount&) = nullptr;
    // Its own settings, besides those that every sensor has. May be null.
    std::vector<Setting> (*settings)(const ProjectData&, SensorMount&) = nullptr;
    // Where it looks, in its own frame, where ahead is +X.
    std::vector<Vec3> (*rays)(const SensorMount&);
    // What a real one of its kind gets wrong, besides what every kind can. May be null.
    // Before the errors of each ray: silences what it does not notice. There are `per_ray` echoes for each ray.
    void (*choose)(const SensorMount&, std::span<Echo>, size_t per_ray) = nullptr;
    // After them, for every ray, also for one without a hit. Only uses `random` when its setting is on.
    void (*spoil)(const SensorMount&, std::span<const Echo> of_ray, std::mt19937& random, SensorReading::Ray&) = nullptr;
    // What the network reads: the shape of its values, the values, and what they mean, for an exported brain.
    // Changing these makes brains that were trained with the old ones useless.
    std::vector<int> (*shape)(const SensorMount&);
    void (*write)(const SensorMount&, const SensorReading&, std::span<float> out);
    std::string (*meaning)(const ProjectData&, const SensorMount&);
    // What a brain that learned with `trained` would read differently from `now`, of its own settings. In the words of
    // Connect Brain, which looks at range, rate, view and place itself. May be null.
    std::vector<std::string> (*differs)(const SensorMount& trained, const SensorMount& now) = nullptr;
};

const SensorSpec& SpecOf(SensorKind kind);
// In the order of SensorKind.
std::span<const SensorSpec* const> AllSensorSpecs();

inline std::vector<Vec3> SensorRays(const SensorMount& s) { return SpecOf(s.kind).rays(s); }

// The number to show first: the nearest distance in metres, or how strongly it is pushed in m/s2.
inline float MainValue(const SensorMount& s, const SensorReading& now) { return SpecOf(s.kind).feels ? Length(now.felt) : now.nearest; }
inline const char* MainUnit(const SensorMount& s) { return SpecOf(s.kind).feels ? unit::kAcceleration : unit::kMetres; }

// ---- Its errors ----
void ApplyPreset(SensorMount& s, const SensorPreset& preset);
// By the key of its name, of its own kind.
void ApplyPreset(SensorMount& s, std::string_view name);
// The one it is like right now, null = its own mix.
const SensorPreset* PresetOf(const SensorMount& s);
// Without any errors. Its range, rate and view do not count.
extern const SensorPreset kPerfect;
bool IsPerfect(const SensorMount& s);
// Gives it the errors of the first preset. Its range, rate, view and number of values stay as they are.
void MakeRealistic(SensorMount& s);

// ---- Of a grid ----
// Its columns and rows, within what it can have.
inline constexpr uint32_t kMaxGridSide = 32;
std::array<uint32_t, 2> GridOf(const SensorMount& s);
// How many metres along a ray are one metre of what the sensor reports: 1, unless it measures straight ahead.
// `ahead` is how far the ray gets ahead per metre. 0 = it looks too far to the side to ever get there.
float StretchOf(const SensorMount& s, float ahead);

// ---- Of one that follows something ----
// The object or trigger it follows, if that is there. Nothing while none is chosen.
std::optional<EntityRef> TargetOf(const ProjectData& p, const SensorMount& s);
bool FollowsNext(const SensorMount& s);                      // it follows kNextObject, which TargetOf() does not know
bool HasTarget(const ProjectData& p, const SensorMount& s);  // whether there is anything for it to follow
// What it reads at `at` when its target is at `target`, without noise.
SensorReading TrackerReading(const SensorMount& s, const Rigid& at, const std::optional<Vec3>& target);

}  // namespace boron::core
