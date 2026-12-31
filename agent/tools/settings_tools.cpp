#include "agent/tools/areas.h"
#include "agent/tools/things.h"
#include "core/help.h"
#include "core/settings/names.h"
#include "core/settings/setting.h"
#include "core/text.h"

#include <algorithm>

// The settings of everything, with the same limits as in the Inspector.
namespace boron::agent {

namespace {

using core::Say;
using core::Word;

ToolResult List(const Workplace& at, const Inputs& in) {
    const Found item = FindWithSettings(at.project, in.Text("item"));
    if (!item) return Failed(item.why);
    const std::string name = NameOf(at.project, item.id);
    const auto settings = core::SettingsOf(at.project, item.id);
    if (settings.empty()) return Answer(Say("ai_tool.settings.none", {{"name", name}}));
    std::string out = "# " + name;
    for (const auto& s : settings) out += "\n- **" + std::string(Word(s.name)) + "** " + core::ValueText(s) + " (" + core::LimitsText(s) + ")";
    // Where it says what they mean.
    const auto* page = core::PageOf(at.project, item.id);
    if (page || item.id == core::kProjectSettings) out += "\n\n" + Say("ai_tool.settings.explained", {{"name", page ? Word(page->name) : name}});
    return Answer(out);
}

ToolResult Set(const Workplace& at, const Inputs& in) {
    const Found item = FindWithSettings(at.project, in.Text("item"));
    if (!item) return Failed(item.why);
    if (std::string why = LockedNote(at, item.id); !why.empty()) return Failed(std::move(why));
    const std::string name = NameOf(at.project, item.id), wanted = in.Text("name");
    auto settings = core::SettingsOf(at.project, item.id);
    if (settings.empty()) return Failed(Say("ai_tool.settings.none", {{"name", name}}));
    const auto it = std::find_if(settings.begin(), settings.end(), [&](const auto& s) { return core::SameName(Word(s.name), wanted); });
    if (it == settings.end()) {
        std::vector<std::string> names;
        for (const auto& s : settings) names.emplace_back(Word(s.name));
        return Failed(Say("ai_tool.settings.unknown", {{"name", name}, {"setting", wanted}, {"settings", Join(names)}}));
    }
    const std::string setting = Word(it->name), before = core::ValueText(*it);
    if (std::string why = core::SetValue(*it, in.Value("value")); !why.empty()) return Failed(std::move(why));
    const std::string after = core::ValueText(*it);
    if (after == before) return Answer(Say("ai_tool.settings.same", {{"setting", setting}, {"name", name}, {"value", after}}));
    KeepPair(at, item.id);
    return Changed(item.id == core::kProjectSettings ? Say("ai_tool.settings.changed", {{"setting", setting}, {"from", before}, {"to", after}})
                                                     : Say("ai_tool.settings.changed_of", {{"setting", setting}, {"name", name}, {"from", before}, {"to", after}}));
}

constexpr ToolInput kList[] = {{"item", "ai_tool.input.item_or_project"}};
constexpr ToolInput kSet[] = {{"item", "ai_tool.input.item_or_project"}, {"name", "ai_tool.input.setting"}, {"value", "ai_tool.input.value", InputKind::Value}};

constexpr Tool kTools[] = {
    {ToolArea::Settings, "list", "ai_tool.about.settings_list", kList, false, List},
    {ToolArea::Settings, "set", "ai_tool.about.settings_set", kSet, true, Set},
};

}  // namespace

std::span<const Tool> SettingsTools() { return kTools; }

}  // namespace boron::agent
