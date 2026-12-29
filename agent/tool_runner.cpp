#include "agent/tool_runner.h"

#include "core/text.h"

#include <exception>
#include <utility>

namespace boron::agent {

using core::Say;

ToolResult ToolRunner::RunOn(const ToolCall& call, core::ProjectData& p) const {
    const Tool* tool = FindTool(tools_, call.tool);
    if (!tool) return Failed(Say("ai_tool.wrong.unknown", {{"tool", call.tool}}));
    nlohmann::json inputs = call.inputs;
    if (std::string why = CheckInputs(*tool, inputs); !why.empty()) return Failed(std::move(why));
    try {
        return tool->run({p, *project_}, Inputs(std::move(inputs)));
    } catch (const std::exception& e) {  // an AI can send anything, and must not be able to end the program
        return Failed(Say("ai_tool.wrong.error", {{"tool", call.tool}, {"error", e.what()}}));
    }
}

ToolResult ToolRunner::Run(ToolCall call) {
    if (!draft_) made_from_ = project_->Version();
    core::ProjectData p = draft_ ? *draft_ : project_->Project();
    ToolResult result = RunOn(call, p);
    if (!result.ok || result.change.empty()) return result;
    draft_ = std::move(p);
    changes_.push_back(result.change);
    done_.push_back(std::move(call));
    return result;
}

std::string ToolRunner::Apply() {
    if (done_.empty()) return {};
    core::ProjectData p = project_->Project();
    if (draft_ && made_from_ == project_->Version()) {
        p = std::move(*draft_);
    } else {
        for (const auto& call : done_) {
            if (const ToolResult result = RunOn(call, p); !result.ok) return result.text;
        }
    }
    draft_.reset();  // next time it starts from the project as it is then
    project_->Replace(std::move(p));
    return {};
}

}  // namespace boron::agent
