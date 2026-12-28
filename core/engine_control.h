#pragma once

#include "core/components/engine_kinds.h"

#include <array>
#include <vector>

// What an engine is told: by the network, by the engine it follows, or by the user, and the limits of that.
namespace boron::core {

// The engines the network controls, in the order of its output values. Those that follow another one are not in it.
std::vector<const EngineMount*> NetworkEngines(const ProjectData& p);
// The engine whose command another one copies. It has to be there and must not follow one itself.
const EngineMount* LeaderOf(const ProjectData& p, const EngineMount& e);
// Whether the network controls it, by itself or through the engine it follows.
bool InNetwork(const ProjectData& p, const EngineMount& e);
// Whether the network tells it a place between its limits. Only hinges and pistons with limits can do that.
bool GoesToPosition(const EngineMount& e);
// The place, in degrees or metres, that a command of -1 to 1 stands for. 0 is as built, or the limit nearest to that.
float PositionFor(const EngineMount& e, float command);
float CommandFor(const EngineMount& e, float position);
// The least and most power an engine may be told to give, in % of its max force. Always at least 1 apart. They do not
// count while a hinge or piston is told a position instead.
std::array<float, 2> PowerLimits(const EngineMount& e);
// What a new engine of its kind starts with.
void SetUsualPowerLimits(EngineMount& e);
// The speed above which a wheel's motor no longer drives it but holds it back, in rpm. 0 = none.
float TopSpeed(const EngineMount& e);
// The limits of its safe power, which may also be 0: off.
std::array<float, 2> SafePowerLimits(const EngineMount& e);
// What an engine does while the network does not control it, and the limits of that value. A thruster
// pushes with a fixed share of its force; a hinge or piston stays at a position.
std::array<float, 2> HoldLimits(const EngineMount& e);
float HoldValue(const EngineMount& e);
// The same, but one that follows another takes its share of what that one does.
float HoldValue(const ProjectData& p, const EngineMount& e);

}  // namespace boron::core
