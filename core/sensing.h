#pragma once

#include "core/components/sensor_kinds.h"
#include "core/scene_compiler.h"

#include <deque>
#include <functional>
#include <optional>
#include <random>
#include <vector>

struct mjData_;

// What the sensors of one running scene report: when each of them measures, what its rays hit, the errors that every kind
// can have, and when a reading arrives. What is special about a kind is in its own file in core/components/sensors/.
namespace boron::core {

class Sensing {
public:
    struct Target {
        Vec3 at;    // its middle
        int geom;   // its shape in MuJoCo
    };
    // What a sensor follows, where it is right now. `from` is where the sensor is.
    using FindTarget = std::function<std::optional<Target>(size_t sensor, const Vec3& from)>;

    // `p` and `scene` have to stay where they are for as long as this is used.
    Sensing(const ProjectData& p, const CompiledScene& scene, FindTarget target);

    // Every sensor measures now and reports it at once, as at the start of an episode. `differs` picks the errors that
    // stay the same for a whole episode; without it there are none of those.
    void Restart(mjData_* d, std::mt19937& random, bool differs);
    // Those that are due do.
    void Update(mjData_* d, std::mt19937& random);
    void ContinueFrom(const Sensing& other);

    const std::vector<SensorReading>& Readings() const noexcept { return readings_; }
    bool OnRobot(size_t sensor) const { return mounts_[sensor].body >= 0; }
    // Where it is in the world.
    Vec3 PlaceOf(size_t sensor, const mjData_* d) const;

private:
    struct Mount {
        int body = -1;               // -1 = not on the robot
        Rigid local;
        std::vector<Vec3> dirs;      // in that body
        float sun = 1;               // the share of its range that sunlight leaves
        bool needs_facing = false;   // whether it matters how directly it hits something
    };
    // What changes while it runs.
    struct Running {
        double next_update = 0;
        Vec3 fixed_error = {0, 0, 0};    // only the first counts for distances
        double delay = 0;                // s
        std::deque<std::pair<double, SensorReading>> on_the_way;  // and when each arrives
        // Of one that spins: the turn it is in.
        SensorReading turn;
        double turn_start = 0;
        size_t turned = 0;               // rays of it that are measured
        bool turning = false;
    };

    void Begin(size_t sensor, mjData_* d, std::mt19937& random, double now, bool at_once);
    void GoOnTurning(size_t sensor, mjData_* d, std::mt19937& random, double until);
    void Report(size_t sensor, SensorReading&& reading, double now, bool at_once);
    // `count` rays from `first` on.
    void Measure(size_t sensor, size_t first, size_t count, mjData_* d, std::mt19937& random, SensorReading& out);
    SensorReading Follow(size_t sensor, mjData_* d, std::mt19937& random);
    SensorReading Feel(size_t sensor, mjData_* d, std::mt19937& random);
    // The first thing on the way, also behind glass. `sees` has a value for every geom group. Changes `distance` and `at`.
    int LookBehind(mjData_* d, const Vec3& from, const Vec3& dir, const unsigned char* sees, int own_body, Wave wave, float reach, int geom, float& distance, Struck& at) const;
    Struck StruckAt(int geom, const Vec3& dir, const double* normal) const;

    const ProjectData* p_;
    const CompiledScene* scene_;
    FindTarget target_;
    std::vector<Finish> finishes_;   // by geom
    bool any_finish_ = false;        // whether one of them is not the usual one
    int ground_ = -1;                // its geom
    std::vector<Mount> mounts_;
    std::vector<Running> running_;
    std::vector<SensorReading> readings_;
    bool accelerations_ready_ = false;
    // Reused by every reading.
    std::vector<double> dirs_, distances_, normals_;
    std::vector<int> geoms_;
    std::vector<Echo> echoes_;
    std::vector<float> stretches_;
};

}  // namespace boron::core
