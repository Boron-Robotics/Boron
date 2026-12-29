#include "studio/agent/tool_agent.h"

#include "agent/command.h"

#include <utility>

namespace boron::studio {

bool ToolAgent::CanAnswer(const std::string& question) const { return agent::IsCommand(question) || other_->CanAnswer(question); }

void ToolAgent::Ask(const std::string& question, const AgentView& view) {
    if (!agent::IsCommand(question)) return other_->Ask(question, view);
    agent::ToolRunner tools(project_);
    auto result = agent::RunCommand(tools, question);
    answer_ = book_->Keep(std::move(result.text), std::move(tools));
}

std::optional<AgentAnswer> ToolAgent::Poll(float seconds) {
    return answer_ ? std::exchange(answer_, std::nullopt) : other_->Poll(seconds);
}

void ToolAgent::Stop() {
    answer_.reset();
    other_->Stop();
}

void ToolAgent::Forget() {
    book_->Forget();
    other_->Forget();
}

}  // namespace boron::studio
