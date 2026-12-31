#include "core/components/engines/engines.h"

#include "core/settings/setting_names.h"

// Turns the part it is on around its axis, like a joint, a flap or a wheel.
namespace boron::core::engines {

constinit const EngineSpec kHinge = {
    .kind = EngineKind::Hinge,
    .saved = "Hinge",
    .new_name = "Hinge",
    .name = "kind.hinge.name",
    .a = "kind.hinge.a",
    .exported = "hinge",
    .turns = true,
    .axis = {0, 1, 0},
    .range = {-30, 30},
    .farthest = 180,
    .gives_all_at = 5,
    .max_force = setting::kMaxTorque,
    .hold = setting::kStaysAt,
    .sets = "engine_sets.angle",
    .lowest = setting::kLowestAngle,
    .highest = setting::kHighestAngle,
    .most_force = 10000,
    .longest_range = 360,
    .range_slider = 180,
};

}  // namespace boron::core::engines
