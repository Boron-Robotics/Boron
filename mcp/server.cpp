#include "mcp/server.h"

#include "agent/instructions.h"
#include "agent/tool_schema.h"
#include "core/scene_data.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace boron::mcp {

using nlohmann::json;

namespace {

// All that a server with only tools has to know is the same in these. The newest comes first.
constexpr std::array kVersions = {"2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05"};

// Why a message has no answer, with the numbers of JSON-RPC.
struct Wrong {
    int code;
    std::string text;
};
constexpr int kNotJson = -32700, kNoRequest = -32600, kNoMethod = -32601, kBadInputs = -32602, kFailed = -32603;

json Error(const json& id, const Wrong& why) { return {{"jsonrpc", "2.0"}, {"id", id}, {"error", {{"code", why.code}, {"message", why.text}}}}; }

std::string TextOf(const json& object, const char* name) {
    const auto it = object.is_object() ? object.find(name) : object.end();
    return it != object.end() && it->is_string() ? it->get<std::string>() : std::string();
}

// "claude-code" as "Claude Code".
std::string AsTitle(std::string name) {
    std::string out;
    bool first = true;
    for (const char c : name) {
        const bool gap = c == '-' || c == '_' || c == ' ' || static_cast<unsigned char>(c) < 32;
        if (!gap) out += first ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
        else if (!out.empty() && out.back() != ' ') out += ' ';
        first = gap;
    }
    while (out.ends_with(' ')) out.pop_back();
    if (out.ends_with(" Ai")) out.back() = 'I';
    return out;
}

}  // namespace

std::optional<std::string> Server::Answer(const std::string& line) {
    if (std::all_of(line.begin(), line.end(), [](unsigned char c) { return std::isspace(c); })) return std::nullopt;
    const json message = json::parse(line, nullptr, false);
    if (message.is_discarded()) return agent::Written(Error(nullptr, {kNotJson, "That is not JSON"}));
    if (!message.is_array()) {
        const auto answer = AnswerOne(message);
        return answer ? std::optional(agent::Written(*answer)) : std::nullopt;
    }
    // Several at once, which one of the versions allows.
    if (message.empty()) return agent::Written(Error(nullptr, {kNoRequest, "There is nothing in it"}));
    json answers = json::array();
    for (const auto& one : message) if (auto answer = AnswerOne(one)) answers.push_back(std::move(*answer));
    return answers.empty() ? std::nullopt : std::optional(agent::Written(answers));
}

std::optional<json> Server::AnswerOne(const json& message) {
    const std::string method = TextOf(message, "method");
    if (!message.is_object() || method.empty()) {
        if (message.is_object() && (message.contains("result") || message.contains("error"))) return std::nullopt;  // we never ask anything
        return Error(nullptr, {kNoRequest, "That is not a request"});
    }
    const auto id = message.find("id");
    if (id == message.end()) return std::nullopt;  // only for our information
    const auto given = message.find("params");
    const json params = given != message.end() && given->is_object() ? *given : json::object();
    try {
        json result = json::object();
        if (method == "initialize") result = Welcome(params);
        else if (method == "tools/list") result = List();
        else if (method == "tools/call") result = Call(params);
        else if (method != "ping") throw Wrong{kNoMethod, "Boron does not know " + method};
        return json{{"jsonrpc", "2.0"}, {"id", *id}, {"result", std::move(result)}};
    } catch (const Wrong& why) {
        return Error(*id, why);
    } catch (const std::exception& e) {
        return Error(*id, {kFailed, e.what()});
    }
}

json Server::Welcome(const json& params) {
    app_.clear();
    if (const auto app = params.find("clientInfo"); app != params.end()) {
        app_ = AsTitle(TextOf(*app, "title"));
        if (app_.empty()) app_ = AsTitle(TextOf(*app, "name"));
    }
    if (app_.empty()) app_ = "Another App";
    const std::string wanted = TextOf(params, "protocolVersion");
    const bool known = std::find(kVersions.begin(), kVersions.end(), wanted) != kVersions.end();
    return {{"protocolVersion", known ? wanted : kVersions.front()},
            {"capabilities", {{"tools", json::object()}}},
            {"serverInfo", {{"name", "boron"}, {"title", "Boron"}, {"version", std::string(core::GetBuildInfo().version)}}},
            {"instructions", agent::Instructions(agent::Where::OtherApp)}};
}

json Server::List() const {
    json list = json::array();
    for (const auto& tool : tools_) {
        json hints = {{"readOnlyHint", !tool.changes}, {"openWorldHint", false}};
        if (tool.changes) hints["destructiveHint"] = std::string_view(tool.name).starts_with("remove");
        list.push_back({{"name", agent::SentName(tool)}, {"description", agent::ToolAbout(tool)}, {"inputSchema", agent::InputSchema(tool)}, {"annotations", std::move(hints)}});
    }
    return {{"tools", std::move(list)}};
}

json Server::Call(const json& params) const {
    const std::string name = TextOf(params, "name");
    const auto tool = std::find_if(tools_.begin(), tools_.end(), [&](const agent::Tool& t) { return agent::SentName(t) == name; });
    if (tool == tools_.end()) throw Wrong{kBadInputs, "Boron has no tool called " + name};
    const auto inputs = params.find("arguments");
    const ToolReply reply = run_(*tool, inputs == params.end() || inputs->is_null() ? json::object() : *inputs);
    return {{"content", json::array({{{"type", "text"}, {"text", reply.text}}})}, {"isError", !reply.ok}};
}

}  // namespace boron::mcp
