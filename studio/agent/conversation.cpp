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
}

void Conversation::Toggle(AgentChange& change) {
    using State = AgentChange::State;
    if (!agent_->Set(change, change.Waiting())) return;
    switch (change.state) {
        case State::Done: change.state = State::Undone; break;
        case State::Undone: change.state = State::Done; break;
        case State::Suggested: change.state = State::Applied; break;
        case State::Applied: change.state = State::Suggested; break;
    }
}

}  // namespace boron::studio
