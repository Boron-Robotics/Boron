#include "core/components/engines/engines.h"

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
};

}  // namespace boron::core::engines
