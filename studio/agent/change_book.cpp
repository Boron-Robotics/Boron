#include "studio/agent/change_book.h"

#include "core/text.h"

#include <utility>

namespace boron::studio {

AgentAnswer ChangeBook::Keep(std::string text, agent::ToolRunner tools) {
    AgentAnswer answer{std::move(text)};
    if (tools.Changes().empty()) return answer;
    answer.changes = {.texts = tools.Changes(), .state = AgentChanges::State::Suggested, .id = ++last_};
    Work work{std::move(tools)};
    if (!project_.IsTraining()) {
        if (std::string why = Apply(work); !why.empty()) return {std::move(why)};
        answer.changes.state = AgentChanges::State::Done;
    }
    done_.emplace(last_, std::move(work));
    return answer;
}

std::string ChangeBook::Apply(Work& work) {
    const uint64_t before = project_.Version();
    if (std::string why = work.tools.Apply(); !why.empty()) return why;
    work.before = before;
    work.after = project_.Version();
    return {};
}

std::string ChangeBook::Set(const AgentChanges& changes, bool in_project) {
    const auto it = done_.find(changes.id);
    if (it == done_.end()) return core::Word("ai.change.too_late");
    Work& work = it->second;
    if (!in_project) return project_.GoBackTo(work.before) ? std::string() : core::Word("ai.change.too_late");
    return work.before == project_.Version() && project_.GoForwardTo(work.after) ? std::string() : Apply(work);
}

void ChangeBook::Look(AgentChanges& changes) const {
    const auto it = done_.find(changes.id);
    if (it == done_.end()) return;
    const Work& work = it->second;
    const uint64_t now = project_.Version();
    // The user can also undo and redo with the keys.
    if (work.after && now == work.after) changes.Move(true);
    else if (work.after && now == work.before) changes.Move(false);
    changes.can_set = changes.Waiting() || (now == work.after && project_.CanGoBackTo(work.before));
}

}  // namespace boron::studio
