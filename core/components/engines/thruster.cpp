#include "core/components/engines/engines.h"

#include "core/settings/setting_names.h"

// Pushes the part it is on, like a propeller or a rocket engine.
namespace boron::core::engines {

constinit const EngineSpec kThruster = {
    .kind = EngineKind::Thruster,
    .saved = "Thruster",
    .new_name = "Thruster",
    .name = "kind.thruster.name",
    .a = "kind.thruster.a",
    .exported = "thruster",
    .moves = false,
    .axis = {0, 0, 1},
    .power_min = 0,  // most cannot push backward
    .hold = setting::kFixedPower,
};

}  // namespace boron::core::engines
