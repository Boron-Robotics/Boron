#pragma once

#include "core/scene_data.h"

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// What a new project can start with. Every starter has its own folder here, with its code, its description and, when it
// has one, its 3D model. A new one needs a folder, its kind in core/scene_data.h, its name in starters.h and in the list in
// starter_templates.cpp, its texts and its files in CMakeLists.txt.
namespace boron::starter_templates {

struct Starter {
    core::ProjectTemplateKind kind;
    const char* saved;         // in project files, so it never changes
    // Its card in the Project Hub: the keys of its texts.
    const char* title;
    const char* about;
    std::array<const char*, 2> chips;
    const char* project_name;  // suggested for the new project
    // Fills a new, empty project: the ground, the start and the goal, and the robot with its motors, its sensors and a
    // network that is ready to train.
    void (*make)(core::ProjectData& p);
    // Its 3D model, a file in its folder that ships with the app, with one node for every part of its robot, in the same
    // order and at the same place. Null when it is drawn as plain shapes.
    const char* model = nullptr;
    // What the camera shows when the project is opened for the first time, as an id. Null = its robot.
    const char* shown_first = nullptr;
    // What the card of such a project says instead of "Ready", as a key. May be null.
    const char* status = nullptr;
};

// In the order they are offered.
std::span<const Starter* const> AllStarters();
// Null for the kinds without a robot, and for a name that no starter has.
const Starter* Find(core::ProjectTemplateKind kind);
const Starter* Find(std::string_view saved);

// Fills a new, empty project, also for the kinds without a starter.
void Fill(core::ProjectTemplateKind kind, core::ProjectData& p);
// Shows the 3D model of a starter, once it is in the project, on the parts of its robot.
void ShowModel(core::ProjectData& p, const std::string& relpath);
// See Starter::shown_first. Empty when the project does not have it (any more).
std::vector<std::string> ShownFirst(const core::ProjectData& p);

}  // namespace boron::starter_templates
