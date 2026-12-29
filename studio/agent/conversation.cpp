#include "studio/agent/conversation.h"

#include <utility>

namespace boron::studio {

bool Conversation::Ask(std::string question, const AgentView& view) {
    const size_t from = question.find_first_not_of(" \n\t"), to = question.find_last_not_of(" \n\t");
    if (thinking_ || from == std::string::npos) return false;
    question = question.substr(from, to - from + 1);
    agent_->Ask(question, view);
    messages_.push_back({.mine = true, .text = std::move(question), .changes = {}});
    thinking_ = true;
    return true;
}

void Conversation::Update(float seconds) {
    for (auto& m : messages_) if (!m.changes.texts.empty()) agent_->Look(m.changes);
    if (!thinking_) return;
    if (auto answer = agent_->Poll(seconds)) {
        messages_.push_back({.mine = false, .text = std::move(answer->text), .changes = std::move(answer->changes)});
        thinking_ = false;
    }
}

void Conversation::Stop() {
    if (thinking_) agent_->Stop();
    thinking_ = false;
}

void Conversation::StartOver() {
    Stop();
    messages_.clear();
    agent_->Forget();
}

void Conversation::Toggle(ChatMessage& message) {
    const bool in_project = message.changes.Waiting();
    if (std::string why = agent_->Set(message.changes, in_project); !why.empty()) {
        messages_.push_back({.mine = false, .text = std::move(why)});
        return;
    }
    message.changes.Move(in_project);
}

}  // namespace boron::studio
