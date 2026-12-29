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

// What one answer did to the project, or suggests. All of it is taken back or applied together.
struct AgentChanges {
    enum class State : uint8_t { Done, Undone, Suggested, Applied };
    std::vector<std::string> texts;  // one for each change
    State state = State::Done;
    bool can_set = true;             // whether it can be taken back or applied now
    uint32_t id = 0;                 // for the agent

    bool Waiting() const noexcept { return state == State::Suggested || state == State::Undone; }  // it is not in the project
    // It was suggested before, and is one again without being in the project.
    void Move(bool in_project) noexcept {
        const bool suggested = state == State::Suggested || state == State::Applied;
        state = in_project ? (suggested ? State::Applied : State::Done) : suggested ? State::Suggested : State::Undone;
    }
};

struct AgentAnswer {
    std::string text;
    AgentChanges changes = {};
};

// Who answers. All empty while nobody is connected.
struct AgentIdentity {
    std::string name, company, model;
};

// Who answers in the chat. The chat knows only this.
class Agent {
public:
    virtual ~Agent() = default;
    virtual void Ask(const std::string& question, const AgentView& view) = 0;
    // The answer, once it is there. Call it every frame with the time since the last one, in seconds.
    virtual std::optional<AgentAnswer> Poll(float seconds) = 0;
    virtual void Stop() = 0;
    // Puts changes into the project or takes them back. Returns why that is not possible, or nothing.
    virtual std::string Set(const AgentChanges& changes, bool in_project) = 0;
    // Brings them up to date with the project, which the user may have changed. Called every frame.
    virtual void Look(AgentChanges&) const {}
    // The conversation is gone, so none of its changes will be asked for again.
    virtual void Forget() {}
    // What it is busy with, in a few words, or nothing.
    virtual std::string Doing() const { return {}; }
    virtual AgentIdentity Who() const { return {}; }
    // Otherwise an AI has to be connected first.
    virtual bool CanAnswer(const std::string&) const { return true; }
};

}  // namespace boron::studio
