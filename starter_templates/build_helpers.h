#pragma once

#include "core/scene_data.h"
#include "core/signals.h"

#include <string>
#include <utility>
#include <vector>

// What the starters are built with.
namespace boron::starter_templates {

core::TriggerVolume MakeTrigger(
    const char* id, const char* name, core::TriggerKind kind, core::Vec3 pos, core::Vec3 half);

core::RobotPart MakePart(
    const char* id, const char* name, const char* parent, core::Vec3 pos, core::Vec3 half, float mass);

core::EngineMount MakeEngine(
    const char* id, const char* name, core::EngineKind kind, const char* part,
    core::Vec3 pos, core::Vec3 axis, float max_force, float lag, float range);

// The next four place things as seen from the middle of the robot (+X ahead, +Z up), wherever their part is and
// however it is turned. The parts above have to be there already.
core::RobotPart& AddPartAt(core::ProjectData& p, const char* id, const char* name, const char* parent, core::ProxyShape shape,
                           core::Vec3 at, core::Vec3 half, float mass, core::Vec3 rot_deg = {0, 0, 0});

core::EngineMount& AddEngineAt(core::ProjectData& p, const char* id, const char* name, core::EngineKind kind, const char* part,
                               core::Vec3 at, core::Vec3 axis, float max_force, float lag);

// A motor that goes to the place the brain chooses, in degrees or metres from how it was built.
core::EngineMount& AddServoAt(core::ProjectData& p, const char* id, const char* name, core::EngineKind kind, const char* part,
                              core::Vec3 at, core::Vec3 axis, float max_force, float lag, float lowest, float highest);

core::SensorMount& AddSensorAt(core::ProjectData& p, const char* id, const char* name, core::SensorKind kind, const char* part, core::Vec3 at, core::Vec3 rot_deg);

// Something that stands still.
core::Obstacle& AddBlock(core::ProjectData& p, const std::string& group, const char* id, const char* name, core::Vec3 at, core::Vec3 half);

// A group that keeps the Hierarchy short. It stands at 0, 0, 0, so what is in it keeps its place.
std::string AddGroup(core::ProjectData& p, const char* id, const char* name);

void SetAero(core::RobotPart& p, float area, core::Vec3 normal);

// The usual ones learn slowly on a computer without a big graphics card.
void SetQuickTrainer(core::ProjectData& p);

// The last step of a starter: the nodes of its robot, and a network that is ready to train. It has what the network
// reads, two layers of 64, and one value for every engine it controls.
using Signals = std::vector<std::pair<const char*, core::SignalKind>>;  // a part, engine or the robot, and what it tells
void WireBrain(core::ProjectData& p, const Signals& signals);

}  // namespace boron::starter_templates
