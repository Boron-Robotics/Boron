#include "studio/panels/settings_help.h"

#include "core/scene_data.h"
#include "core/text.h"
#include "core/touch_rules.h"
#include "studio/ui/components.h"

#include <algorithm>

namespace boron::studio {

using namespace ui;
using core::tr;

HelpValues SettingValuesOf(const core::ProjectData& p) {
    const auto num = [](double v, const char* unit = "") { return FormatNumber(v) + unit; };
    const auto on = [](bool v) { return std::string(tr(v ? "common.on_title" : "common.off_title")); };
    const auto& s = p.sim;
    const auto& t = p.trainer;
    const auto& r = p.rewards;
    const int chosen = core::ChosenTouchRules(p);
    return {
        {tr("setting.instances"), num(s.parallel_instances)},
        {tr("setting.keep_smooth"), on(s.ui_friendly_priority)},
        {tr("setting.physics_rate"), num(s.physics_hz, " Hz")},
        {tr("setting.brain_rate"), num(s.brain_hz, " Hz")},
        {tr("setting.steps_per_action"), num(s.physics_hz / std::max(1u, s.brain_hz))},
        {tr("setting.max_episode"), num(s.max_episode_sec, " s")},
        {tr("setting.algorithm"), core::NameOf(t.algo)},
        {tr("setting.optimizer"), core::NameOf(t.optimizer)},
        {tr("setting.batch_size"), num(t.batch_size)},
        {tr("setting.mini_batch"), num(t.mini_batch)},
        {tr("setting.epochs"), num(t.epochs)},
        {tr("setting.learn_rate"), num(t.learning_rate)},
        {tr("setting.gamma"), num(t.gamma)},
        {tr("setting.entropy"), num(t.entropy_coef)},
        {tr("setting.progress"), num(r.progress)},
        {tr("setting.progress_around"), on(r.progress_around)},
        {tr("setting.goal_bonus"), num(r.goal_bonus)},
        {tr("setting.reach"), num(r.reach)},
        {tr("setting.lift"), num(r.lift)},
        {tr("setting.object_bonus"), num(r.object_bonus)},
        {tr("setting.pace"), num(r.pace)},
        {tr("setting.pace_speed"), num(r.pace_speed)},
        {tr("setting.alive"), num(r.alive)},
        {tr("setting.crash"), num(r.crash_penalty)},
        {tr("setting.clearance"), num(r.clearance)},
        {tr("setting.attitude"), num(r.attitude_penalty)},
        {tr("setting.effort"), num(r.effort_penalty)},
        {tr("setting.smoothness"), num(r.smoothness_penalty)},
        {tr("setting.time"), num(r.time_penalty)},
        {tr("setting.touch"), num(r.touch_penalty)},
        {tr("setting.hard_landing"), num(r.hard_landing)},
        {tr("card.touch_rules"), chosen ? tr("touch_rule.changed", {{"count", chosen}}) : tr("touch_rule.automatic")},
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
    defaults.erase(tr("setting.steps_per_action"));  // worked out, not set
    window_.Render(tr("view.settings_help"), core::SettingHelpTexts(), now, defaults);
}

}  // namespace boron::studio
