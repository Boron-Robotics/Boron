#include "core/components/engines/engines.h"

#include "core/settings/setting_names.h"

// Slides the part it is on along its axis.
namespace boron::core::engines {

constinit const EngineSpec kPiston = {
    .kind = EngineKind::Piston,
    .saved = "Piston",
    .new_name = "Piston",
    .name = "kind.piston.name",
    .a = "kind.piston.a",
    .exported = "piston",
    .axis = {0, 0, 1},
    .range = {-0.1f, 0.1f},
    .farthest = 10,
    .gives_all_at = 0.01,
    .hold = setting::kStaysAt,
    .sets = "engine_sets.position",
    .lowest = setting::kShortest,
    .highest = setting::kLongest,
    .longest_range = 100,
};

}  // namespace boron::core::engines
