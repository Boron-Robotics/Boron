#include "mcp/door.h"

#include "agent/tool_schema.h"
#include "core/environment_variables.h"
#include "core/text.h"

#include <algorithm>
#include <cstdlib>

namespace boron::mcp {

using core::Word;
using nlohmann::json;
using State = local_link::Caller::State;

std::filesystem::path MeetingPlace() {
    // Someone who tries things out has other settings, and so another place to meet.
    if (const char* folder = std::getenv(core::variables::kConfigFolder); folder && *folder) return std::filesystem::path(folder) / "link";
    return local_link::UserFolder() / "Boron" / "link";
}

ToolReply WayIn::Run(const agent::Tool& tool, const json& inputs) {
    constexpr std::chrono::seconds kWait(45);  // Boron may be busy with a window of the system
    const auto reply = caller_.Ask(agent::Written({{"tool", tool.FullName()}, {"inputs", inputs}}), kWait);
    switch (reply.state) {
        case State::NobodyThere: return {false, Word("mcp.not_running")};
        case State::Several: return {false, Word("mcp.several")};
        case State::Lost: return {false, Word("mcp.lost")};
        case State::NoAnswer: return {false, Word("mcp.no_answer")};
        case State::Fine: break;
    }
    const json answer = json::parse(reply.text, nullptr, false);
    if (!answer.is_object() || !answer.contains("ok") || !answer["ok"].is_boolean() || !answer.contains("text") || !answer["text"].is_string()) return {false, Word("mcp.lost")};
    return {answer["ok"].get<bool>(), answer["text"].get<std::string>()};
}

bool Door::Open(bool open) {
    if (!open) host_.reset();
    else if (!host_) host_ = local_link::Host::Open(place_);
    return IsOpen() == open;
}

std::vector<std::string> Door::Apps() const {
    auto out = host_ ? host_->Connected() : std::vector<std::string>();
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

void Door::Serve(const Run& run) {
    while (host_) {
        const auto request = host_->Next();
        if (!request) return;
        const json asked = json::parse(request->text, nullptr, false);
        ToolReply reply{false, Word("mcp.not_understood")};
        if (asked.is_object() && asked.contains("tool") && asked["tool"].is_string()) {
            reply = run(request->from, {asked["tool"].get<std::string>(), asked.value("inputs", json::object())});
        }
        host_->Answer(request->id, agent::Written({{"ok", reply.ok}, {"text", reply.text}}));
    }
}

}  // namespace boron::mcp
