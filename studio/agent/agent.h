#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace boron::studio {

enum class AgentScreen : uint8_t { Scene, Blueprint, Preview, Train };

// What the user has in front of them, which goes along with every question.
struct AgentView {
    AgentScreen screen = AgentScreen::Scene;
    std::vector<std::string> sees;  // in words: what is selected, the state of the training
};

// Something the AI did to the project, or thinks the user should do.
struct AgentChange {
    enum class State : uint8_t { Done, Undone, Suggested, Applied };
    std::string text;
    State state = State::Done;

    bool Waiting() const noexcept { return state == State::Suggested || state == State::Undone; }  // it is not in the project
};

struct AgentAnswer {
    std::string text;
    std::vector<AgentChange> changes;
};

// Who answers in the chat. The chat knows only this, so connecting a real AI means writing one more of these.
class Agent {
public:
    virtual ~Agent() = default;
    virtual void Ask(const std::string& question, const AgentView& view) = 0;
    // The answer, once it is there. Call it every frame with the time since the last one, in seconds.
    virtual std::optional<AgentAnswer> Poll(float seconds) = 0;
    virtual void Stop() = 0;
    // Puts a change into the project or takes it back. Returns whether that worked.
    virtual bool Set(const AgentChange& change, bool in_project) = 0;
    // True when the answers are made up, which the chat then says.
    virtual bool IsSample() const { return false; }
};

}  // namespace boron::studio
