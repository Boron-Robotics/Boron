#pragma once

#include "agent/tool.h"

#include <span>

// The tools of every area, each in its own file here.
namespace boron::agent {

std::span<const Tool> SceneTools();
std::span<const Tool> WorldTools();
std::span<const Tool> SettingsTools();
std::span<const Tool> NetworkTools();
std::span<const Tool> TrainingTools();
std::span<const Tool> HelpTools();

}  // namespace boron::agent
