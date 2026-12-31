#include "agent/tools/areas.h"
#include "core/numbers.h"
#include "core/text.h"
#include "core/training_text.h"

// How the training goes. Starting and stopping one is up to the user.
namespace boron::agent {

namespace {

using core::Say;
using core::Word;

ToolResult Read(const Workplace& at, const Inputs&) {
    const core::Training* t = at.around.LastTraining();
    if (!t) return Answer(Word("ai_tool.training.none"));
    const auto& s = t->status;
    std::string out = "# " + std::string(core::StateText(s.state));
    const auto row = [&](const char* name, const std::string& value) { out += "\n- **" + std::string(name) + "** " + value; };
    if (!s.error.empty()) out += "\n" + s.error;
    if (!s.warning.empty()) out += "\n" + s.warning;
    row(Word("training.time"), core::TimeText(s.active_seconds));
    row(Word("setting.instances"), std::to_string(t->options.robots));
    row(Word("training.episodes"), std::to_string(s.episodes));
    if (s.episodes) {
        row(Word("field.average_score"), core::ScoreText(s.recent_score));
        row(Word("field.reached_goal"), core::GoalsText(s.recent_goals));
        row(Word("ai_tool.training.crashed"), core::GoalsText(static_cast<double>(s.crashes) / static_cast<double>(s.episodes)));
    }
    if (s.has_best) row(Word("training.best_saved"), core::ScoreText(s.best_score));
    row(Word("training.times_learned"), std::to_string(s.updates));
    row(Word("ai_tool.training.exploration"), core::GoalsText(s.exploration));
    return Answer(out);
}

ToolResult Check(const Workplace& at, const Inputs&) {
    const auto notes = at.around.CheckTraining();
    std::string out;
    for (const auto& note : notes) {
        if (note.level == core::CheckLevel::Ok) continue;
        out += "\n- " + (note.level == core::CheckLevel::Error ? "**" + std::string(Word("ai_tool.training.has_to")) + "** " : std::string()) + note.text;
    }
    return Answer(out.empty() ? Word("ai_tool.training.ready") : Word("ai_tool.training.notes") + out);
}

constexpr Tool kTools[] = {
    {ToolArea::Training, "read", "ai_tool.about.training_read", {}, false, Read},
    {ToolArea::Training, "check", "ai_tool.about.training_check", {}, false, Check},
};

}  // namespace

std::span<const Tool> TrainingTools() { return kTools; }

}  // namespace boron::agent
