// The "Responses" format of OpenAI, which xAI and DeepSeek understand too.
//   https://developers.openai.com/api/reference/resources/responses
//   https://docs.grok.com/developers/rest-api-reference/inference/responses
//   https://api-docs.deepseek.com/guides/responses_api/
#include "agent/connector/format_helpers.h"

#include <algorithm>
#include <cctype>

namespace boron::agent {

using nlohmann::json;

namespace {

class ResponsesFormat : public Format {
public:
    internet::Request Ask(const Server& at, const Question& q) const override {
        json input = json::array(), tools = json::array();
        for (const Turn& turn : q.turns) {
            if (turn.who == Turn::Who::User) input.push_back({{"role", "user"}, {"content", turn.text}});
            else if (turn.who == Turn::Who::Tools) {
                for (const auto& o : turn.outputs) input.push_back({{"type", "function_call_output"}, {"call_id", o.id}, {"output", o.text}});
            } else if (turn.original.is_array()) {
                for (const auto& item : turn.original) input.push_back(item);
            } else {
                input.push_back({{"role", "assistant"}, {"content", turn.text}});
            }
        }
        for (const Tool& tool : q.tools) tools.push_back(DescribeTool(tool));
        const json body = {{"model", q.model}, {"instructions", q.instructions}, {"input", std::move(input)}, {"tools", std::move(tools)},
                           {"store", false}};  // the provider need not remember it: everything goes along each time
        return Get(at, AskPath(), Written(body));
    }

    AiAnswer ReadAnswer(const json& body, std::span<const Tool> tools) const override {
        if (const json& error = PartOf(body, "error"); !error.is_null()) return {.problem = ReadError(0, body)};
        const json& output = PartOf(body, "output");
        if (!output.is_array()) return {.problem = {AiError::Unreadable}};
        AiAnswer out;
        bool refused = false;
        for (const auto& item : output) {
            const std::string type = TextIn(item, "type");
            if (type == "function_call") {
                const std::string arguments = TextIn(item, "arguments");
                json inputs = arguments.empty() ? json::object() : json::parse(arguments, nullptr, false);
                if (inputs.is_discarded()) inputs = arguments;  // the tool then says what is wrong
                out.turn.calls.push_back({TextIn(item, "call_id"), NameFromSent(tools, TextIn(item, "name")), std::move(inputs)});
            } else if (type == "message") {
                for (const auto& part : PartOf(item, "content")) {
                    out.turn.text += TextIn(part, "text");
                    refused |= TextIn(part, "type") == "refusal";
                }
            }
        }
        if (TextIn(body, "status") == "incomplete") {
            const bool filtered = TextIn(PartOf(body, "incomplete_details"), "reason") == "content_filter";
            return {.problem = {filtered ? AiError::Refused : AiError::CutShort}};
        }
        if (refused && out.turn.text.empty()) return {.problem = {AiError::Refused}};
        out.turn.original = output;
        return out;
    }

    Problem ReadError(int status, const json& body) const override {
        const json& error = PartOf(body, "error");
        // An object, or a text with its code beside it.
        const std::string message = error.is_string() ? error.get<std::string>() : TextIn(error, "message");
        const std::string code = error.is_string() ? TextIn(body, "code") : TextIn(error, "code"), type = TextIn(error, "type");
        const auto is = [&](std::string_view name) { return code == name || type == name; };
        AiError e = ErrorOfStatus(status);
        if (is("credit_balance_exhausted") || is("insufficient_quota") || code.ends_with("_limit_exceeded")) {
            // "rate_limit_exceeded" is not about money.
            e = is("rate_limit_exceeded") ? AiError::TooManyRequests : AiError::NoCredit;
        } else if (is("context_length_exceeded")) e = AiError::TooLong;
        else if (is("model_not_found")) e = AiError::ModelNotFound;
        else if (is("rate_limit_exceeded")) e = AiError::TooManyRequests;
        else if (is("server_is_overloaded") || is("server_error")) e = AiError::Busy;
        else if (status == 400 && Mentions(message, "api key")) e = AiError::WrongKey;  // of xAI
        else if (status == 403 && Mentions(message, "credit")) e = AiError::NoCredit;
        return {e, message};
    }

protected:
    virtual const char* AskPath() const { return "/v1/responses"; }
    static internet::Request Get(const Server& at, const std::string& path, std::string body = {}) {
        internet::Request out{.url = at.address + path, .headers = {{"Authorization", "Bearer " + at.key}}, .body = std::move(body)};
        if (!out.body.empty()) out.headers.push_back({"Content-Type", "application/json"});
        return out;
    }
    virtual json DescribeTool(const Tool& tool) const {
        return {{"type", "function"}, {"name", SentName(tool)}, {"description", ToolAbout(tool)}, {"parameters", InputSchema(tool)}};
    }
};

class ChatGpt : public ResponsesFormat {
public:
    internet::Request AskForModels(const Server& at) const override { return Get(at, "/v1/models"); }

    // The list does not say what a model is for, so that is read from its name.
    std::vector<Model> ReadModels(const json& body) const override {
        struct Found { std::string id; int64_t made; };
        std::vector<Found> found;
        for (const auto& m : PartOf(body, "data")) {
            const std::string id = TextIn(m, "id");
            const json& made = PartOf(m, "created");
            if (Chats(id)) found.push_back({id, made.is_number_integer() ? made.get<int64_t>() : 0});
        }
        std::stable_sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.made > b.made; });
        std::vector<Model> out;
        for (auto& f : found) out.push_back({f.id, f.id});
        return out;
    }

private:
    static bool Chats(std::string_view id) {
        const auto digit = [&](size_t i) { return i < id.size() && std::isdigit(static_cast<unsigned char>(id[i])); };
        if (!id.starts_with("gpt-") && !(id.starts_with("o") && digit(1))) return false;
        for (const char* other : {"audio", "realtime", "image", "transcribe", "tts", "search", "instruct", "embedding", "moderation", "research"}) {
            if (id.find(other) != std::string_view::npos) return false;
        }
        // "gpt-x-2026-05-01" is "gpt-x" as it was on that day.
        return !(id.size() > 11 && id[id.size() - 11] == '-' && digit(id.size() - 10) && id[id.size() - 6] == '-' && id[id.size() - 3] == '-');
    }
    json DescribeTool(const Tool& tool) const override {
        json out = ResponsesFormat::DescribeTool(tool);
        out["strict"] = false;  // it would ask for every input, also those that are not needed
        return out;
    }
};

class Grok : public ResponsesFormat {
public:
    internet::Request AskForModels(const Server& at) const override { return Get(at, "/v1/language-models"); }

    std::vector<Model> ReadModels(const json& body) const override {
        std::vector<Model> out;
        for (const auto& m : PartOf(body, "models")) {
            const json& writes = PartOf(m, "output_modalities");
            if (writes.is_array() && std::find(writes.begin(), writes.end(), "text") == writes.end()) continue;
            if (const std::string id = TextIn(m, "id"); !id.empty()) out.push_back({id, id});
        }
        return out;
    }
};

class DeepSeek : public ResponsesFormat {
public:
    internet::Request AskForModels(const Server& at) const override { return Get(at, "/models"); }

    std::vector<Model> ReadModels(const json& body) const override {
        std::vector<Model> out;
        for (const auto& m : PartOf(body, "data")) {
            const std::string id = TextIn(m, "id"), name = TextIn(m, "name");
            if (!id.empty()) out.push_back({id, name.empty() ? id : name});
        }
        return out;
    }

    Problem ReadError(int status, const json& body) const override {
        Problem out = ResponsesFormat::ReadError(status, body);
        // Has no code of its own.
        if (status == 400 && Mentions(out.detail, "context length")) out.error = AiError::TooLong;
        return out;
    }

private:
    const char* AskPath() const override { return "/responses"; }
};

}  // namespace

const Format& ChatGptFormat() {
    static const ChatGpt format;
    return format;
}

const Format& GrokFormat() {
    static const Grok format;
    return format;
}

const Format& DeepSeekFormat() {
    static const DeepSeek format;
    return format;
}

}  // namespace boron::agent
