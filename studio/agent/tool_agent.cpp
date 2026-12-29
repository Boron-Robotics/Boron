#include "studio/agent/tool_agent.h"

#include "agent/command.h"
#include "core/text.h"

#include <utility>

namespace boron::studio {

void ToolAgent::Ask(const std::string& question, const AgentView& view) {
    if (!agent::IsCommand(question)) return other_->Ask(question, view);
    Work work{agent::ToolRunner(project_)};
    const auto result = agent::RunCommand(work.tools, question);
    answer_ = AgentAnswer{result.text};
    if (work.tools.Changes().empty()) return;
    auto& changes = answer_->changes;
    changes = {.texts = work.tools.Changes(), .state = AgentChanges::State::Suggested, .id = ++last_};
    if (!project_.IsTraining()) {
        if (std::string why = Apply(work); !why.empty()) {
            answer_ = AgentAnswer{std::move(why)};
            return;
        }
        changes.state = AgentChanges::State::Done;
    }
    done_.emplace(last_, std::move(work));
}

std::optional<AgentAnswer> ToolAgent::Poll(float seconds) {
    return answer_ ? std::exchange(answer_, std::nullopt) : other_->Poll(seconds);
}

void ToolAgent::Stop() {
    answer_.reset();
    other_->Stop();
}

void ToolAgent::Forget() {
    done_.clear();
    other_->Forget();
}

std::string ToolAgent::Apply(Work& work) {
    const uint64_t before = project_.Version();
    if (std::string why = work.tools.Apply(); !why.empty()) return why;
    work.before = before;
    work.after = project_.Version();
    return {};
}

std::string ToolAgent::Set(const AgentChanges& changes, bool in_project) {
    const auto it = done_.find(changes.id);
    if (it == done_.end()) return other_->Set(changes, in_project);
    Work& work = it->second;
    if (!in_project) return project_.GoBackTo(work.before) ? std::string() : core::Word("ai.change.too_late");
    return work.before == project_.Version() && project_.GoForwardTo(work.after) ? std::string() : Apply(work);
}

void ToolAgent::Look(AgentChanges& changes) const {
    const auto it = done_.find(changes.id);
    if (it == done_.end()) return other_->Look(changes);
    const Work& work = it->second;
    const uint64_t now = project_.Version();
    // The user can also undo and redo with the keys.
    if (work.after && now == work.after) changes.Move(true);
    else if (work.after && now == work.before) changes.Move(false);
    changes.can_set = changes.Waiting() || (now == work.after && project_.CanGoBackTo(work.before));
}

}  // namespace boron::studio
