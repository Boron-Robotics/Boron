// The generateContent format of Google.
//   https://ai.google.dev/api/generate-content
#include "agent/connector/format_helpers.h"

#include <algorithm>
#include <array>

namespace boron::agent {

using nlohmann::json;

namespace {

class Gemini : public Format {
public:
    internet::Request AskForModels(const Server& at) const override { return Get(at, "/v1beta/models?pageSize=1000"); }

    std::vector<Model> ReadModels(const json& body) const override {
        std::vector<Model> out;
        for (const auto& m : PartOf(body, "models")) {
            std::string id = TextIn(m, "name");
            if (id.starts_with("models/")) id = id.substr(7);
            const json& can = PartOf(m, "supportedGenerationMethods");
            if (!id.starts_with("gemini-") || !can.is_array() || std::find(can.begin(), can.end(), "generateContent") == can.end()) continue;
            // The list does not say what a model writes, so that is read from its name.
            const bool other = std::any_of(kOther.begin(), kOther.end(), [&](const char* o) { return id.find(o) != std::string::npos; });
            if (other) continue;
            const std::string name = TextIn(m, "displayName");
            out.push_back({id, name.empty() ? id : name});
        }
        return out;
    }

    internet::Request Ask(const Server& at, const Question& q) const override {
        json contents = json::array(), tools = json::array();
        for (const Turn& turn : q.turns) {
            if (turn.who == Turn::Who::User) contents.push_back({{"role", "user"}, {"parts", {{{"text", turn.text}}}}});
            else if (turn.who == Turn::Who::Ai) contents.push_back(turn.original.is_object() ? turn.original : json{{"role", "model"}, {"parts", {{{"text", turn.text}}}}});
            else {
                json parts = json::array();
                for (const auto& o : turn.outputs) {
                    json r = {{"name", SentName(q.tools, o.tool)}, {"response", {{o.ok ? "result" : "error", o.text}}}};
                    if (!o.id.empty()) r["id"] = o.id;
                    parts.push_back({{"functionResponse", std::move(r)}});
                }
                contents.push_back({{"role", "user"}, {"parts", std::move(parts)}});
            }
        }
        for (const Tool& tool : q.tools) {
            json t = {{"name", SentName(tool)}, {"description", ToolAbout(tool)}};
            if (!tool.inputs.empty()) t["parametersJsonSchema"] = InputSchema(tool);
            tools.push_back(std::move(t));
        }
        json body = {{"systemInstruction", {{"parts", {{{"text", q.instructions}}}}}}, {"contents", std::move(contents)}};
        if (!tools.empty()) body["tools"] = json::array({{{"functionDeclarations", std::move(tools)}}});
        return Get(at, "/v1beta/models/" + std::string(q.model) + ":generateContent", Written(body));
    }

    AiAnswer ReadAnswer(const json& body, std::span<const Tool> tools) const override {
        const json& candidates = PartOf(body, "candidates");
        if (!candidates.is_array() || candidates.empty()) {
            return {.problem = {TextIn(PartOf(body, "promptFeedback"), "blockReason").empty() ? AiError::Unreadable : AiError::Refused}};
        }
        const std::string stop = TextIn(candidates[0], "finishReason");
        if (stop == "MAX_TOKENS") return {.problem = {AiError::CutShort}};
        for (const char* no : {"SAFETY", "RECITATION", "BLOCKLIST", "PROHIBITED_CONTENT", "SPII"}) if (stop == no) return {.problem = {AiError::Refused}};
        const json& content = PartOf(candidates[0], "content");
        const json& parts = PartOf(content, "parts");
        if (!parts.is_array() || (stop != "STOP" && !stop.empty())) return {.problem = {AiError::Unreadable, stop}};
        AiAnswer out;
        for (const auto& part : parts) {
            if (const json& call = PartOf(part, "functionCall"); call.is_object()) {
                out.turn.calls.push_back({TextIn(call, "id"), NameFromSent(tools, TextIn(call, "name")), PartOf(call, "args")});
            } else if (PartOf(part, "thought") != json(true)) {  // what it thinks is not for the user
                out.turn.text += TextIn(part, "text");
            }
        }
        out.turn.original = content;
        out.turn.original["role"] = "model";
        return out;
    }

    Problem ReadError(int status, const json& body) const override {
        const json& error = PartOf(body.is_array() && !body.empty() ? body[0] : body, "error");
        const std::string message = TextIn(error, "message");
        AiError e = ErrorOfStatus(status);
        if (status == 400 && Mentions(message, "api key")) e = AiError::WrongKey;
        else if ((status == 400 || status == 403) && Mentions(message, "billing")) e = AiError::NoCredit;
        else if (status == 400 && Mentions(message, "token count")) e = AiError::TooLong;
        return {e, message};
    }

private:
    static constexpr std::array kOther = {"image", "tts", "audio", "live", "embedding", "transcribe", "computer-use", "robotics", "translate"};

    static internet::Request Get(const Server& at, const std::string& path, std::string body = {}) {
        internet::Request out{.url = at.address + path, .headers = {{"x-goog-api-key", at.key}}, .body = std::move(body)};
        if (!out.body.empty()) out.headers.push_back({"Content-Type", "application/json"});
        return out;
    }
};

}  // namespace

const Format& GeminiFormat() {
    static const Gemini format;
    return format;
}

}  // namespace boron::agent
