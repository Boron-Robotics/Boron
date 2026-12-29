#include "studio/agent/app_requests.h"

#include "core/text.h"

namespace boron::studio {

mcp::ToolReply RunForApp(const std::string& app, const agent::ToolCall& call, EditorAccess& project, ChangeBook& book, Conversation& talk) {
    const agent::Tool* tool = agent::FindTool(agent::AllTools(), call.tool);
    if (tool && tool->changes && project.IsTraining()) return {false, core::Word("mcp.training")};
    agent::ToolRunner tools(project);
    const agent::ToolResult result = tools.Run(call);
    if (!result.ok || tools.Changes().empty()) return {result.ok, result.Said()};
    AgentAnswer done = book.Keep({}, std::move(tools));
    if (done.changes.texts.empty()) return {false, std::move(done.text)};  // why it could not be kept
    talk.Add({.mine = false, .text = {}, .changes = std::move(done.changes), .from = app});
    return {true, result.Said()};
}

}  // namespace boron::studio
