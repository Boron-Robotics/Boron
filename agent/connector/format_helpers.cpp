#include "agent/connector/format_helpers.h"

#include <algorithm>
#include <cctype>

namespace boron::agent {

using nlohmann::json;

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
