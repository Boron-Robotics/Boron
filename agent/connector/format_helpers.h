#pragma once

#include "agent/connector/format.h"
#include "agent/tool_schema.h"

// What the formats have in common.
namespace boron::agent {

// Empty, or null, when it is not there or something else.
std::string TextIn(const nlohmann::json& object, const char* name);
const nlohmann::json& PartOf(const nlohmann::json& object, const char* name);

bool Mentions(std::string_view text, std::string_view part);  // upper and lower case are the same
// What a status of HTTP means to everyone.
AiError ErrorOfStatus(int status);

}  // namespace boron::agent
