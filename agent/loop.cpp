#include "agent/loop.h"

#include "agent/instructions.h"

#include <utility>

namespace boron::agent {

void Loop::Ask(const std::string& question, const std::string& around) {
    Stop();
    before_ = turns_.size();
    rounds_ = 0;
    turns_.push_back({.who = Turn::Who::User, .text = around.empty() ? question : "[" + around + "]\n\n" + question});
    runner_.emplace(project_, tools_);
    Send();
}

void Loop::Send() { asking_ = connector_.Ask(turns_, tools_, Instructions(Where::Chat)); }

Loop::Done Loop::End(Problem problem, std::string text) {
    if (problem) turns_.resize(before_);
    Done done{.problem = problem, .text = std::move(text), .tools = problem ? ToolRunner(project_, tools_) : std::move(*runner_)};
    asking_.reset();
    runner_.reset();
    last_tool_ = nullptr;
    return done;
}

std::optional<Loop::Done> Loop::Poll() {
    if (!asking_) return std::nullopt;
    auto answer = asking_->Poll();
    if (!answer) return std::nullopt;
    if (answer->problem) return End(std::move(answer->problem), {});
    turns_.push_back(answer->turn);
    if (answer->turn.calls.empty()) return End({}, std::move(answer->turn.text));
    if (++rounds_ > kMostRounds) return End({AiError::TooManySteps}, {});
    Turn results{.who = Turn::Who::Tools};
    for (auto& call : answer->turn.calls) {
        if (const Tool* tool = FindTool(tools_, call.tool)) last_tool_ = tool;
        ToolResult result = runner_->Run({call.tool, call.inputs});
        std::string text = std::move(result.text);
        if (!result.change.empty()) text = result.change + (text.empty() ? "" : ". " + text);
        results.outputs.push_back({std::move(call.id), std::move(call.tool), std::move(text), result.ok});
    }
    turns_.push_back(std::move(results));
    Send();
    return std::nullopt;
}

void Loop::Stop() {
    if (!asking_) return;
    asking_.reset();
    runner_.reset();
    last_tool_ = nullptr;
    turns_.resize(before_);
}

void Loop::Forget() {
    Stop();
    turns_.clear();
}

}  // namespace boron::agent
