#pragma once

#include "agent/tool_runner.h"
#include "studio/agent/agent.h"
#include "studio/agent/editor_access.h"

#include <map>
#include <memory>

namespace boron::studio {

// Runs the tools that the user types, such as /scene.add kind=piston on=Body, and leaves every other question to
// someone else.
class ToolAgent : public Agent {
public:
    ToolAgent(EditorAccess& project, std::unique_ptr<Agent> other) : project_(project), other_(std::move(other)) {}

    void Ask(const std::string& question, const AgentView& view) override;
    std::optional<AgentAnswer> Poll(float seconds) override;
    void Stop() override;
    std::string Set(const AgentChanges& changes, bool in_project) override;
    void Look(AgentChanges& changes) const override;
    void Forget() override;
    bool IsSample() const override { return other_->IsSample(); }

private:
    // What a request did, to take it back or do it again.
    struct Work {
        agent::ToolRunner tools;
        uint64_t before = 0, after = 0;  // versions of the project, 0 = it was never applied
    };
    std::string Apply(Work& work);

    EditorAccess& project_;
    std::unique_ptr<Agent> other_;
    std::optional<AgentAnswer> answer_;
    std::map<uint32_t, Work> done_;
    uint32_t last_ = 0;
};

}  // namespace boron::studio
