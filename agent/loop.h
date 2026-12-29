#pragma once

#include "agent/connector/connector.h"
#include "agent/tool_runner.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace boron::agent {

// One conversation with an AI: asks it, runs the tools it wants, gives it their answers, and so on until it is done.
class Loop {
public:
    static constexpr int kMostRounds = 20;  // of tools, for one question

    struct Done {
        Problem problem = {};
        std::string text = {};  // the answer
        ToolRunner tools;       // with what it changed, which is not in the project yet
    };

    Loop(Connector& connector, ProjectAccess& project, std::span<const Tool> tools = AllTools()) : connector_(connector), project_(project), tools_(tools) {}

    // `around` is what the user has in front of them.
    void Ask(const std::string& question, const std::string& around);
    // Every frame. A question that failed leaves nothing behind: no change, and nothing in the conversation.
    std::optional<Done> Poll();
    void Stop();
    void Forget();
    // The last tool that ran for this question, or null.
    const Tool* LastTool() const noexcept { return last_tool_; }

private:
    void Send();
    Done End(Problem problem, std::string text);

    Connector& connector_;
    ProjectAccess& project_;
    std::span<const Tool> tools_;
    std::vector<Turn> turns_;
    size_t before_ = 0;  // turns before this question
    int rounds_ = 0;
    std::unique_ptr<Asking> asking_;
    std::optional<ToolRunner> runner_;
    const Tool* last_tool_ = nullptr;
};

}  // namespace boron::agent
