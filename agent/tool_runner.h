#pragma once

#include "agent/tool_list.h"

#include <optional>
#include <string>
#include <vector>

namespace boron::agent {

struct ToolCall {
    std::string tool;  // "scene.add"
    nlohmann::json inputs = nlohmann::json::object();
};

// Runs the tools of one request, which may be several. They work on a copy of the project, so nothing changes until
// Apply(). That is also what makes a suggestion: a request that waits for the user.
class ToolRunner {
public:
    explicit ToolRunner(ProjectAccess& project, std::span<const Tool> tools = AllTools()) : project_(&project), tools_(tools) {}

    // Each sees what the ones before it changed. One that fails changes nothing.
    ToolResult Run(ToolCall call);
    // What Apply() does, one entry for every change.
    const std::vector<std::string>& Changes() const noexcept { return changes_; }
    // Puts all of it into the project, as one undo step. When the project has changed since, everything is done again on
    // the new one. Returns why that is not possible any more, or nothing. It may be called again after undo.
    std::string Apply();

private:
    ToolResult RunOn(const ToolCall& call, core::ProjectData& p) const;

    ProjectAccess* project_;
    std::span<const Tool> tools_;
    std::optional<core::ProjectData> draft_;
    uint64_t made_from_ = 0;  // the version that the draft was copied from
    std::vector<ToolCall> done_;
    std::vector<std::string> changes_;
};

}  // namespace boron::agent
