#include "agent/tool_schema.h"

#include "core/text.h"

#include <algorithm>

namespace boron::agent {

using nlohmann::json;

std::string SentName(const Tool& tool) { return std::string(core::NameOf(tool.area)) + "_" + tool.name; }

std::string SentName(std::span<const Tool> tools, const std::string& full_name) {
    const auto it = std::find_if(tools.begin(), tools.end(), [&](const Tool& t) { return t.FullName() == full_name; });
    return it == tools.end() ? full_name : SentName(*it);
}

std::string NameFromSent(std::span<const Tool> tools, const std::string& sent) {
    const auto it = std::find_if(tools.begin(), tools.end(), [&](const Tool& t) { return SentName(t) == sent; });
    return it == tools.end() ? sent : it->FullName();  // one that does not exist gets that as its answer
}

std::string ToolAbout(const Tool& tool) { return core::Word(tool.about); }

json InputSchema(const Tool& tool) {
    json properties = json::object(), needed = json::array();
    for (const auto& input : tool.inputs) {
        json p = {{"type", "string"}, {"description", core::Word(input.about)}};
        switch (input.kind) {
            case InputKind::Text:
                if (input.choices) p["enum"] = input.choices();
                break;
            case InputKind::Number: p["type"] = "number"; break;
            case InputKind::Point:
                p["type"] = "array";
                p["items"] = {{"type", "number"}};
                break;
            case InputKind::Value: break;  // a text is read as whatever it has to be
        }
        properties[input.name] = std::move(p);
        if (input.needed) needed.push_back(input.name);
    }
    json schema = {{"type", "object"}, {"properties", std::move(properties)}};
    if (!needed.empty()) schema["required"] = std::move(needed);
    return schema;
}

std::string Written(const json& body) { return body.dump(-1, ' ', false, json::error_handler_t::replace); }

}  // namespace boron::agent
