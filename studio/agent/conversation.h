#pragma once

#include "studio/agent/agent.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace boron::studio {

struct ChatMessage {
    bool mine = false;  // from the user
    std::string text;
    AgentChanges changes = {};
    std::string from = {};  // another app that did this, instead of who answers here
};

// What was said in the chat. Knows nothing about how it is drawn.
class Conversation {
public:
    explicit Conversation(std::unique_ptr<Agent> agent) : agent_(std::move(agent)) {}

    // Returns false for an empty question, or while the last one is still being answered.
    bool Ask(std::string question, const AgentView& view);
    void Update(float seconds);  // every frame
    void Stop();
    void StartOver();
    // Something that nobody asked for here.
    void Add(ChatMessage message) { messages_.push_back(std::move(message)); }
    // Takes the changes of an answer back, or puts them into the project.
    void Toggle(ChatMessage& message);

    bool Thinking() const noexcept { return thinking_; }
    std::vector<ChatMessage>& Messages() noexcept { return messages_; }
    const Agent& Who() const noexcept { return *agent_; }

private:
    std::unique_ptr<Agent> agent_;
    std::vector<ChatMessage> messages_;
    bool thinking_ = false;
};

}  // namespace boron::studio
