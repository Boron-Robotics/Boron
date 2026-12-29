// The Messages format of Anthropic.
//   https://platform.claude.com/docs/en/api/messages
#include "agent/connector/format_helpers.h"

namespace boron::agent {

using nlohmann::json;

namespace {

constexpr const char* kVersion = "2026-10-21";
constexpr int kLongestAnswer = 16000;  // in tokens, with what it thinks

class Claude : public Format {
public:
    internet::Request AskForModels(const Server& at) const override { return Get(at, "/v1/models?limit=1000"); }

    std::vector<Model> ReadModels(const json& body) const override {
        std::vector<Model> out;
        for (const auto& m : PartOf(body, "data")) {
            const std::string id = TextIn(m, "id"), name = TextIn(m, "display_name");
            if (!id.empty()) out.push_back({id, name.empty() ? id : name});
        }
        return out;
    }

    internet::Request Ask(const Server& at, const Question& q) const override {
        json messages = json::array(), tools = json::array();
        for (const Turn& turn : q.turns) {
            if (turn.who == Turn::Who::User) messages.push_back({{"role", "user"}, {"content", turn.text}});
            else if (turn.who == Turn::Who::Ai) messages.push_back({{"role", "assistant"}, {"content", turn.original.is_array() ? turn.original : json(turn.text)}});
            else {
                json results = json::array();  // all of them in one message
                for (const auto& o : turn.outputs) {
                    json r = {{"type", "tool_result"}, {"tool_use_id", o.id}, {"content", o.text}};
                    if (!o.ok) r["is_error"] = true;
                    results.push_back(std::move(r));
                }
                messages.push_back({{"role", "user"}, {"content", std::move(results)}});
            }
        }
        for (const Tool& tool : q.tools) tools.push_back({{"name", SentName(tool)}, {"description", ToolAbout(tool)}, {"input_schema", InputSchema(tool)}});
        const json body = {{"model", q.model}, {"max_tokens", kLongestAnswer}, {"system", q.instructions}, {"tools", std::move(tools)}, {"messages", std::move(messages)},
                           {"cache_control", {{"type", "ephemeral"}}}};  // what was already sent costs less the next time
        return Get(at, "/v1/messages", Written(body));
    }

    AiAnswer ReadAnswer(const json& body, std::span<const Tool> tools) const override {
        const json& content = PartOf(body, "content");
        const std::string stop = TextIn(body, "stop_reason");
        if (stop == "refusal") return {.problem = {AiError::Refused}};
        if (stop == "max_tokens" || stop == "model_context_window_exceeded") return {.problem = {AiError::CutShort}};
        if (!content.is_array()) return {.problem = {AiError::Unreadable}};
        AiAnswer out;
        for (const auto& block : content) {
            const std::string type = TextIn(block, "type");
            if (type == "text") out.turn.text += TextIn(block, "text");
            else if (type == "tool_use") out.turn.calls.push_back({TextIn(block, "id"), NameFromSent(tools, TextIn(block, "name")), PartOf(block, "input")});
        }
        out.turn.original = content;
        return out;
    }

    Problem ReadError(int status, const json& body) const override {
        const json& error = PartOf(body, "error");
        const std::string type = TextIn(error, "type"), message = TextIn(error, "message");
        AiError e = ErrorOfStatus(status);
        if (type == "authentication_error") e = AiError::WrongKey;
        else if (type == "billing_error" || TextIn(PartOf(error, "details"), "error_code") == "enforced_spend_limit_reached") e = AiError::NoCredit;
        else if (type == "overloaded_error") e = AiError::Busy;
        // These two have no name of their own.
        else if (status == 400 && Mentions(message, "credit balance")) e = AiError::NoCredit;
        else if (status == 400 && Mentions(message, "prompt is too long")) e = AiError::TooLong;
        return {e, message};
    }

private:
    static internet::Request Get(const Server& at, const std::string& path, std::string body = {}) {
        internet::Request out{.url = at.address + path, .headers = {{"x-api-key", at.key}, {"anthropic-version", kVersion}}, .body = std::move(body)};
        if (!out.body.empty()) out.headers.push_back({"Content-Type", "application/json"});
        return out;
    }
};

}  // namespace

const Format& ClaudeFormat() {
    static const Claude format;
    return format;
}

}  // namespace boron::agent
