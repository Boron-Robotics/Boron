#pragma once

#include "core/components/sensor_kinds.h"
#include "core/scene_compiler.h"

#include <functional>
#include <optional>
#include <random>
#include <span>
#include <vector>

struct mjData_;

// What the sensors of one running scene report: when each of them measures, what its rays hit, and its errors. What is
// special about a kind is in its own file in core/components/sensors/.
namespace boron::core {

class Sensing {
public:
    // Where what a sensor follows is right now. `from` is where the sensor is.
    using FindTarget = std::function<std::optional<Vec3>(size_t sensor, const Vec3& from)>;

    // `p` and `scene` have to stay where they are for as long as this is used.
    Sensing(const ProjectData& p, const CompiledScene& scene, FindTarget target);

    // Every sensor measures now, as at the start of an episode.
    void Restart(mjData_* d, std::mt19937& random);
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
        double next_update = 0;
    };

    void Measure(size_t sensor, mjData_* d, std::mt19937& random);
    void Follow(size_t sensor, const mjData_* d, std::mt19937& random);

    const ProjectData* p_;
    const CompiledScene* scene_;
    FindTarget target_;
    std::vector<Mount> mounts_;
    std::vector<SensorReading> readings_;
    // Reused by every reading.
    std::vector<double> dirs_, distances_;
    std::vector<int> geoms_;
};

}  // namespace boron::core
