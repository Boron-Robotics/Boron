#include "agent/connector/format_helpers.h"

#include "core/text.h"

#include <algorithm>
#include <cctype>

namespace boron::agent {

using nlohmann::json;

std::string SentName(const Tool& tool) { return std::string(tool.area) + "_" + tool.name; }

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

const json& PartOf(const json& object, const char* name) {
    static const json kNothing;
    if (!object.is_object()) return kNothing;
    const auto it = object.find(name);
    return it == object.end() ? kNothing : *it;
}

std::string TextIn(const json& object, const char* name) {
    const json& part = PartOf(object, name);
    return part.is_string() ? part.get<std::string>() : std::string();
}

bool Mentions(std::string_view text, std::string_view part) {
    return std::search(text.begin(), text.end(), part.begin(), part.end(), [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); }) != text.end();
}

AiError ErrorOfStatus(int status) {
    switch (status) {
        case 401: return AiError::WrongKey;
        case 402: return AiError::NoCredit;
        case 403: return AiError::NotAllowed;
        case 404: return AiError::ModelNotFound;
        case 408: return AiError::TimedOut;
        case 413: return AiError::TooLong;
        case 429: return AiError::TooManyRequests;
        default: return status >= 500 ? AiError::Busy : AiError::Other;
    }
}

}  // namespace boron::agent
