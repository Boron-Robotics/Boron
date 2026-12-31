#include "studio/panels/settings_help.h"

#include "core/scene_data.h"
#include "core/text.h"
#include "core/touch_rules.h"
#include "studio/ui/components.h"

#include <algorithm>

namespace boron::studio {

using namespace ui;
using core::Say;
using core::Word;

HelpValues SettingValuesOf(const core::ProjectData& p) {
    const auto num = [](double v, const char* unit = "") { return FormatNumber(v) + unit; };
    const auto on = [](bool v) { return std::string(Word(v ? "common.on_title" : "common.off_title")); };
    const auto& s = p.sim;
    const auto& t = p.trainer;
    const auto& r = p.rewards;
    const int chosen = core::ChosenTouchRules(p);
    return {
        {Word("setting.instances"), num(s.parallel_instances)},
        {Word("setting.keep_smooth"), on(s.ui_friendly_priority)},
        {Word("setting.physics_rate"), num(s.physics_hz, " Hz")},
        {Word("setting.brain_rate"), num(s.brain_hz, " Hz")},
        {Word("setting.steps_per_action"), num(s.physics_hz / std::max(1u, s.brain_hz))},
        {Word("setting.max_episode"), num(s.max_episode_sec, " s")},
        {Word("setting.algorithm"), core::NameOf(t.algo)},
        {Word("setting.optimizer"), core::NameOf(t.optimizer)},
        {Word("setting.batch_size"), num(t.batch_size)},
        {Word("setting.mini_batch"), num(t.mini_batch)},
        {Word("setting.epochs"), num(t.epochs)},
        {Word("setting.learn_rate"), num(t.learning_rate)},
        {Word("setting.gamma"), num(t.gamma)},
        {Word("setting.entropy"), num(t.entropy_coef)},
        {Word("setting.progress"), num(r.progress)},
        {Word("setting.progress_around"), on(r.progress_around)},
        {Word("setting.goal_bonus"), num(r.goal_bonus)},
        {Word("setting.reach"), num(r.reach)},
        {Word("setting.lift"), num(r.lift)},
        {Word("setting.object_bonus"), num(r.object_bonus)},
        {Word("setting.pace"), num(r.pace)},
        {Word("setting.pace_speed"), num(r.pace_speed)},
        {Word("setting.alive"), num(r.alive)},
        {Word("setting.crash"), num(r.crash_penalty)},
        {Word("setting.clearance"), num(r.clearance)},
        {Word("setting.attitude"), num(r.attitude_penalty)},
        {Word("setting.effort"), num(r.effort_penalty)},
        {Word("setting.smoothness"), num(r.smoothness_penalty)},
        {Word("setting.time"), num(r.time_penalty)},
        {Word("setting.touch"), num(r.touch_penalty)},
        {Word("setting.hard_landing"), num(r.hard_landing)},
        {Word("card.touch_rules"), chosen ? Say("touch_rule.changed", {{"count", chosen}}) : Word("touch_rule.automatic")},
    };
}

void SettingsHelp::Marks(const std::function<void()>& rows) {
    const auto has = [](std::string_view label) { return core::FindHelp(core::SettingHelpTexts(), label) != nullptr; };
    if (const std::string clicked = window_.Marks(has, true, rows); !clicked.empty()) Open(clicked);
}

void SettingsHelp::Render(const core::ProjectData& p, const std::vector<std::pair<std::string, std::string>>& measured) {
    if (!IsOpen()) return;
    HelpValues now = SettingValuesOf(p);
    now.insert(measured.begin(), measured.end());
    HelpValues defaults = SettingValuesOf({});
    defaults.erase(Word("setting.steps_per_action"));  // worked out, not set
    window_.Render(Word("view.settings_help"), core::SettingHelpTexts(), now, defaults);
}

}  // namespace boron::studio
