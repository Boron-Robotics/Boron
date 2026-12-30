#pragma once

#include "core/scene_data.h"

#include <string>
#include <string_view>
#include <vector>

// What a new project can start with. Every starter has its own folder here, with its code and, when it has one, its
// 3D model. A new one needs a folder, a line in Fill(), its kind in core/scene_data.h, its card in the Project Hub and its
// files in CMakeLists.txt.
namespace boron::starter_templates {

// Fills a new, empty project: the ground, the start and the goal, and the robot with its motors, its sensors and a
// network that is ready to train.
void Fill(core::ProjectTemplateKind kind, core::ProjectData& p);

// What a project made from a starter shows when it is opened for the first time, as ids. Empty = its robot.
std::vector<std::string> ShownFirst(const core::ProjectData& p);

// The 3D model of a starter, a file in its folder that ships with the app. Empty when it is drawn as plain shapes.
std::string_view ModelOf(core::ProjectTemplateKind kind);
// Shows that model, once it is in the project, on the parts of its robot. The file has one node for every part, in the
// same order and at the same place.
void ShowModel(core::ProjectData& p, const std::string& relpath);

void MakeRcPlane(core::ProjectData& p);
void MakeRoverMaze(core::ProjectData& p);
void MakeRocketLanding(core::ProjectData& p);
void MakeWalkingDuck(core::ProjectData& p);
void MakeRobotArm(core::ProjectData& p);

}  // namespace boron::starter_templates
