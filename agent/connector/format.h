#pragma once

#include "agent/tool.h"
#include "internet/request.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Every provider wants its questions written in its own way. A format translates between that and what is here, and is
// the only place that knows it. It sends nothing itself.
namespace boron::agent {

// What went wrong, for the person who asked. The words for it are in the studio.
enum class AiError : uint8_t {
    None,
    NotConnected,
    KeyLocked,        // the system did not give the key away
    WrongKey,
    NotAllowed,       // the key is right, but may not do this
    NoCredit,
    TooManyRequests,
    ModelNotFound,
    TooLong,          // the conversation
    Busy,
    Offline,
    TimedOut,
    NotSecure,
    Refused,          // the AI did not want to answer
    CutShort,         // the answer was longer than allowed
    TooManySteps,
    Unreadable,       // the answer makes no sense
    Other,            // `detail` says what
};
struct Problem {
    AiError error = AiError::None;
    std::string detail = {};  // in the words of the provider

    explicit operator bool() const noexcept { return error != AiError::None; }
};

struct ToolRequest {
    std::string id, tool;  // "scene.add"
    nlohmann::json inputs = nlohmann::json::object();
};
struct ToolOutput {
    std::string id, tool, text;
    bool ok = true;
};

// One piece of a conversation.
struct Turn {
    enum class Who : uint8_t { User, Ai, Tools };
    Who who = Who::User;
    std::string text = {};
    std::vector<ToolRequest> calls = {};   // of the AI
    std::vector<ToolOutput> outputs = {};  // of the tools
    // An answer has to go back exactly as it came, with everything that is not for us in it, but only to who gave it.
    nlohmann::json original = {};
    std::string from = {};
};

struct Question {
    std::string_view model, instructions;
    std::span<const Tool> tools;
    std::span<const Turn> turns;
};
struct AiAnswer {
    Problem problem = {};
    Turn turn = {.who = Turn::Who::Ai};
};

struct Model {
    std::string id, name;
};

struct Server {
    std::string address, key;
};

class Format {
public:
    virtual ~Format() = default;
    virtual internet::Request AskForModels(const Server& at) const = 0;
    // Only those that can chat and use tools, the newest first where that is known.
    virtual std::vector<Model> ReadModels(const nlohmann::json& body) const = 0;
    virtual internet::Request Ask(const Server& at, const Question& question) const = 0;
    virtual AiAnswer ReadAnswer(const nlohmann::json& body, std::span<const Tool> tools) const = 0;
    // What an answer that says no means. `body` is null when it could not be read.
    virtual Problem ReadError(int status, const nlohmann::json& body) const = 0;
};

const Format& ChatGptFormat();
const Format& GrokFormat();
const Format& DeepSeekFormat();
const Format& ClaudeFormat();
const Format& GeminiFormat();

}  // namespace boron::agent
