#pragma once

#include "agent/tool_runner.h"

#include <string>
#include <string_view>
#include <variant>

namespace boron::agent {

// A tool that a person typed: /scene.add kind=piston on="Left Leg"
bool IsCommand(std::string_view text);
// The call, or what is wrong with it.
std::variant<ToolCall, std::string> ReadCommand(std::string_view text);
// Runs it, also /help and /help scene.add.
ToolResult RunCommand(ToolRunner& runner, std::string_view text, std::span<const Tool> tools = AllTools());

}  // namespace boron::agent
