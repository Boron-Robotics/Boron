#pragma once

#include "studio/agent/agent.h"

#include <memory>
#include <string>
#include <vector>

namespace boron::studio {

struct ChatMessage {
    bool mine = false;  // from the user
    std::string text;
    std::vector<AgentChange> changes;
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
    // Takes a change back, or puts it into the project.
    void Toggle(AgentChange& change);

    bool Thinking() const noexcept { return thinking_; }
    std::vector<ChatMessage>& Messages() noexcept { return messages_; }
    const Agent& Who() const noexcept { return *agent_; }

private:
    std::unique_ptr<Agent> agent_;
    std::vector<ChatMessage> messages_;
    bool thinking_ = false;
};

}  // namespace boron::studio
