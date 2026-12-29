#pragma once

#include "agent/tool.h"

#include <span>
#include <string>
#include <string_view>

namespace boron::agent {

// Every tool there is, area by area.
std::span<const Tool> AllTools();
const Tool* FindTool(std::span<const Tool> tools, std::string_view full_name);

// All of them in words, or one with everything it needs.
std::string HelpText(std::span<const Tool> tools);
std::string HelpText(const Tool& tool);

}  // namespace boron::agent
