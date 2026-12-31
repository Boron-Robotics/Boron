#include "agent/tools/areas.h"
#include "agent/tools/things.h"
#include "core/help.h"
#include "core/settings/names.h"
#include "core/settings/setting.h"
#include "core/text.h"

#include <algorithm>

// What the question marks explain to a person, for an AI: core/help.h.
namespace boron::agent {

namespace {

using core::Say;
using core::Word;
using Sections = std::vector<core::HelpSection>;

std::string Written(const core::HelpItem& i) {
    std::string out = "- **" + i.title + "** " + i.text;
    if (!i.also.empty()) out += " " + Say("ai_tool.explain.also", {{"settings", Join(i.also)}});
    if (!i.higher.empty()) out += std::string(" ") + Word("help.higher") + " " + i.higher + " " + Word("help.lower") + " " + i.lower;
    return out;
}

bool Explains(const core::HelpItem& i, std::string_view option) {
    return core::SameName(i.title, option) || std::any_of(i.also.begin(), i.also.end(), [&](const auto& name) { return core::SameName(name, option); });
}

// Every sensor and engine in a line, to choose from.
std::string Overview() {
    std::string out;
    for (const bool engines : {false, true}) {
        out += (engines ? "\n\n# " : "# ") + std::string(Word(engines ? "ai_tool.explain.engines" : "ai_tool.explain.sensors"));
        for (const auto& page : core::ComponentPages()) {
            if (page.engine == engines) out += "\n- **" + std::string(Word(page.name)) + "** " + page.sections.at(0).items.at(0).text;
        }
    }
    return out + "\n\n" + Word("ai_tool.explain.more");
}

std::vector<std::string> Topics() {
    std::vector<std::string> out;
    for (const auto& page : core::ComponentPages()) out.emplace_back(Word(page.name));
    out.emplace_back(Word("status.project"));
    return out;
}

struct Topic {
    std::string name;
    const Sections* sections = nullptr;
};
// A kind, the project, or a sensor or engine that is in it.
Topic FindTopic(const core::ProjectData& p, std::string_view about) {
    for (const auto& page : core::ComponentPages()) if (core::SameName(Word(page.name), about)) return {Word(page.name), &page.sections};
    const Found item = FindWithSettings(p, about);
    if (!item) return {};
    if (item.id == core::kProjectSettings) return {Word("status.project"), &core::SettingHelpTexts()};
    if (const auto* page = core::PageOf(p, item.id)) return {Word(page->name), &page->sections};
    return {};
}

ToolResult Read(const Workplace& at, const Inputs& in) {
    const std::string about = in.Text("about"), option = in.Text("option");
    if (about.empty()) return option.empty() ? Answer(Overview()) : Failed(Say("ai_tool.explain.about_what", {{"option", option}}));
    const Topic topic = FindTopic(at.project, about);
    if (!topic.sections) return Failed(Say("ai_tool.explain.unknown", {{"about", about}, {"topics", Join(Topics())}}));

    std::string page;
    std::vector<std::string> options;
    for (const auto& section : *topic.sections) {
        page += (page.empty() ? "# " : "\n\n# ") + topic.name + ": " + section.title;
        for (const auto& i : section.items) {
            if (!option.empty() && Explains(i, option)) return Answer(Written(i));
            page += "\n" + Written(i);
            options.push_back(i.title);
        }
    }
    if (!option.empty()) return Failed(Say("ai_tool.explain.no_option", {{"name", topic.name}, {"option", option}, {"options", Join(options)}}));
    return Answer(page);
}

constexpr ToolInput kRead[] = {{"about", "ai_tool.input.help_about", InputKind::Text, false}, {"option", "ai_tool.input.help_option", InputKind::Text, false}};

constexpr Tool kTools[] = {
    {ToolArea::Help, "read", "ai_tool.about.help_read", kRead, false, Read},
};

}  // namespace

std::span<const Tool> HelpTools() { return kTools; }

}  // namespace boron::agent
