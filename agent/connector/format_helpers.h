#pragma once

#include "agent/connector/format.h"

// What the formats have in common.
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
// Empty, or null, when it is not there or something else.
std::string TextIn(const nlohmann::json& object, const char* name);
const nlohmann::json& PartOf(const nlohmann::json& object, const char* name);

bool Mentions(std::string_view text, std::string_view part);  // upper and lower case are the same
// What a status of HTTP means to everyone.
AiError ErrorOfStatus(int status);

}  // namespace boron::agent
