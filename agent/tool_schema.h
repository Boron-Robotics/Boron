#pragma once

#include "agent/tool.h"

#include <span>
#include <string>

// How the tools are described to an AI, whichever way it is connected.
namespace boron::agent {

// "scene.add" as "scene_add", because not everyone allows a dot, and back.
std::string SentName(const Tool& tool);
std::string SentName(std::span<const Tool> tools, const std::string& full_name);
std::string NameFromSent(std::span<const Tool> tools, const std::string& sent);
std::string ToolAbout(const Tool& tool);
// What it needs, as a JSON schema.
nlohmann::json InputSchema(const Tool& tool);

// Never fails, also not for text that is broken.
std::string Written(const nlohmann::json& body);

}  // namespace boron::agent
