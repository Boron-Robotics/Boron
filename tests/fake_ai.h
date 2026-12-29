#pragma once

#include "agent/connector/connector.h"
#include "agent/tool_runner.h"
#include "tests/fake_server.h"

#include <chrono>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace boron::tests {

// Answers like the providers, each in its own format. Says what it was told to, one answer after the other.
class FakeAi {
public:
    static constexpr const char* kKey = "test-key-1234567890-WXYZ";
    struct Says {
        std::string text = {};
        std::vector<agent::ToolCall> calls = {};
        int status = 200;
        std::string body = {};  // instead of the two above
        int wait_ms = 0;
    };

    FakeAi() : server([this](const FakeServer::Asked& a) { return Answer(a); }) {}

    void Say(Says next) {
        const std::scoped_lock hold(lock_);
        next_.push_back(std::move(next));
    }
    // The bodies of the questions, without the lists of models.
    std::vector<nlohmann::json> Questions() const {
        std::vector<nlohmann::json> out;
        for (const auto& a : server.All()) if (a.method == "POST") out.push_back(nlohmann::json::parse(a.body));
        return out;
    }

    static std::string Written(const std::string& provider, const Says& says) {
        using nlohmann::json;
        json parts = json::array();
        int n = 0;
        const auto sent = [](std::string name) { return name.replace(name.find('.'), 1, "_"); };
        if (provider == "claude") {
            parts.push_back({{"type", "thinking"}, {"thinking", ""}, {"signature", "sealed"}});
            if (!says.text.empty()) parts.push_back({{"type", "text"}, {"text", says.text}});
            for (const auto& c : says.calls) parts.push_back({{"type", "tool_use"}, {"id", "call_" + std::to_string(++n)}, {"name", sent(c.tool)}, {"input", c.inputs}});
            return json{{"content", parts}, {"stop_reason", says.calls.empty() ? "end_turn" : "tool_use"}}.dump();
        }
        if (provider == "gemini") {
            parts.push_back({{"text", "thinking..."}, {"thought", true}});
            if (!says.text.empty()) parts.push_back({{"text", says.text}});
            for (const auto& c : says.calls) parts.push_back({{"functionCall", {{"id", "call_" + std::to_string(++n)}, {"name", sent(c.tool)}, {"args", c.inputs}}}, {"thoughtSignature", "sealed"}});
            return json{{"candidates", {{{"content", {{"role", "model"}, {"parts", parts}}}, {"finishReason", "STOP"}}}}}.dump();
        }
        parts.push_back({{"type", "reasoning"}, {"id", "r1"}, {"summary", json::array()}, {"encrypted_content", "sealed"}});
        if (!says.text.empty()) parts.push_back({{"type", "message"}, {"role", "assistant"}, {"content", {{{"type", "output_text"}, {"text", says.text}}}}});
        for (const auto& c : says.calls) parts.push_back({{"type", "function_call"}, {"call_id", "call_" + std::to_string(++n)}, {"name", sent(c.tool)}, {"arguments", c.inputs.dump()}});
        return json{{"status", "completed"}, {"error", nullptr}, {"output", parts}}.dump();
    }

    FakeServer server;

private:
    FakeServer::Answer Answer(const FakeServer::Asked& a) {
        const auto header = [&](const char* name) { const auto it = a.headers.find(name); return it == a.headers.end() ? std::string() : it->second; };
        const bool claude = a.path.starts_with("/v1/m") && !header("x-api-key").empty(), gemini = a.path.starts_with("/v1beta/");
        const std::string key = claude ? header("x-api-key") : gemini ? header("x-goog-api-key") : header("authorization");
        if (key != (claude || gemini ? "" : "Bearer ") + std::string(kKey)) return {.status = 401, .body = R"({"error":{"type":"authentication_error","message":"bad key )" + key + "\"}}"};
        if (a.method == "GET") {
            if (claude) return {.body = R"({"data":[{"id":"claude-sonnet-5-6","display_name":"Claude Sonnet 5.6"},{"id":"claude-opus-5-6","display_name":"Claude Opus 5.6"}]})"};
            if (gemini) return {.body = R"({"models":[{"name":"models/gemini-3.8-flash","displayName":"Gemini 3.8 Flash","supportedGenerationMethods":["generateContent"]},
                {"name":"models/gemini-3.8-flash-image","displayName":"Pictures","supportedGenerationMethods":["generateContent"]},
                {"name":"models/gemini-embedding-2","supportedGenerationMethods":["embedContent"]},{"name":"models/gemini-4-neon","displayName":"Gemini 4 Neon","supportedGenerationMethods":["generateContent"]}]})"};
            if (a.path == "/v1/language-models") return {.body = R"({"models":[{"id":"grok-4.7","output_modalities":["text"]},{"id":"grok-draw","output_modalities":["image"]},{"id":"grok-4.5","output_modalities":["text"]}]})"};
            if (a.path == "/models") return {.body = R"({"object":"list","data":[{"id":"deepseek-v4-pro","name":"DeepSeek-V4-Pro"},{"id":"deepseek-flash","name":"DeepSeek-V4.1-Flash"}]})"};
            return {.body = R"({"data":[{"id":"gpt-6-luna","created":1},{"id":"gpt-6.2-sol","created":3},{"id":"gpt-6.2-sol-2026-05-01","created":2},{"id":"gpt-image-2","created":9},{"id":"text-embedding-3","created":9}]})"};
        }
        Says says{.text = "Hello."};
        {
            const std::scoped_lock hold(lock_);
            if (!next_.empty()) {
                says = std::move(next_.front());
                next_.pop_front();
            }
        }
        return {.status = says.status, .body = says.body.empty() ? Written(claude ? "claude" : gemini ? "gemini" : "other", says) : says.body, .wait_ms = says.wait_ms};
    }

    std::mutex lock_;
    std::deque<Says> next_;
};

// Calls it every 2 ms until it is true. False when that takes too long.
inline bool Until(const std::function<bool()>& done, std::chrono::seconds most = std::chrono::seconds(10)) {
    const auto end = std::chrono::steady_clock::now() + most;
    while (!done()) {
        if (std::chrono::steady_clock::now() > end) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return true;
}

inline bool ConnectTo(agent::Connector& c, const agent::Provider& p, std::string key = FakeAi::kKey) {
    c.Connect(p, std::move(key));
    return Until([&] { c.Update(); return !c.Busy(); }) && !c.LastProblem();
}

}  // namespace boron::tests
