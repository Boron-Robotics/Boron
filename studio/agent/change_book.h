#pragma once

#include "agent/tool_runner.h"
#include "studio/agent/agent.h"
#include "studio/agent/editor_access.h"

#include <map>

namespace boron::studio {

// Remembers what each answer in the chat did to the project, to take it back or do it again. Whoever runs tools for the
// chat gives them to this.
class ChangeBook {
public:
    explicit ChangeBook(EditorAccess& project) : project_(project) {}

    // An answer with what the tools changed. It is put into the project, or only suggested while a training runs.
    AgentAnswer Keep(std::string text, agent::ToolRunner tools);
    std::string Set(const AgentChanges& changes, bool in_project);  // these three as in Agent
    void Look(AgentChanges& changes) const;
    void Forget() { done_.clear(); }

private:
    struct Work {
        agent::ToolRunner tools;
        uint64_t before = 0, after = 0;  // versions of the project, 0 = it was never applied
    };
    std::string Apply(Work& work);

    EditorAccess& project_;
    std::map<uint32_t, Work> done_;
    uint32_t last_ = 0;
};

}  // namespace boron::studio
