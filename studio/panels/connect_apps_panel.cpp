#include "studio/panels/connect_apps_panel.h"

#include "core/text.h"
#include "studio/ui/chat.h"
#include "studio/ui/components.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>

namespace boron::studio {

using namespace ui;
using core::Say;
using core::Word;

namespace {

// Apps that people have. Others work as well: what they need is the same.
struct AppGuide {
    const char* name;
    const char* (*steps)();
    std::string (*text)(const std::string& program);
};
constexpr std::array kGuides = {
    AppGuide{"Antigravity", [] { return Word("ai.apps.steps_antigravity"); }, SettingsForApps},
    AppGuide{"Claude", [] { return Word("ai.apps.steps_claude"); }, SettingsForApps},
    AppGuide{"Claude Code", [] { return Word("ai.apps.steps_claude_code"); }, CommandForClaudeCode},
};

}  // namespace

std::string SettingsForApps(const std::string& program) {
    const nlohmann::ordered_json settings = {{"mcpServers", {{"boron", {{"command", program}}}}}};
    return settings.dump(2, ' ', false, nlohmann::ordered_json::error_handler_t::replace);
}

std::string CommandForClaudeCode(const std::string& program) { return "claude mcp add --scope user boron -- \"" + program + "\""; }

void ConnectAppsPanel::Render(AppConfigManager& config) {
    if (!open_) return;
    ModalCard("##connect_apps", Word("ai.apps.title"), &open_, 620, [&] {
        Paragraph(TextVariant::Body, TextTone::Secondary, Word("ai.apps.about"));
        Gap(tokens::SpaceMd);
        bool allowed = config.AppsAllowed();
        if (PropertyToggle("##allow", Word("ai.apps.allow"), &allowed)) failed_ = !config.AllowApps(allowed);
        Gap(tokens::SpaceSm);
        if (failed_) {
            Notice(NoticeTone::Error, Word("ai.apps.failed"));
        } else if (const auto apps = config.Apps().Apps(); !apps.empty()) {
            WrapLayout chips(tokens::SpaceSm);
            for (const auto& app : apps) {
                const std::string label = Say("ai.apps.connected", {{"app", app}});
                chips.Next(ChipSize(label).x);
                Chip(label, ChipTone::Green);
            }
        } else {
            Paragraph(TextVariant::Label, TextTone::Secondary, allowed ? Word("ai.apps.nobody") : Word("ai.apps.off"));
        }
        Gap(tokens::SpaceLg);

        Text(TextVariant::HeadingSm, TextTone::Primary, Word("ai.apps.add"));
        Gap(tokens::SpaceSm);
        std::array<std::string_view, kGuides.size()> names;
        std::transform(kGuides.begin(), kGuides.end(), names.begin(), [](const AppGuide& g) { return std::string_view(g.name); });
        FilterPills("##apps", names, &shown_);
        const AppGuide& guide = kGuides[static_cast<size_t>(shown_)];
        Gap(tokens::SpaceSm);
        Paragraph(TextVariant::Body, TextTone::Secondary, guide.steps());
        Gap(tokens::SpaceSm);
        const std::string text = guide.text(ProgramFile("boron_mcp").string());
        const float lines = 1 + static_cast<float>(std::count(text.begin(), text.end(), '\n'));
        const float line_h = MeasureText(TextVariant::MonoValue, "Ag").y;
        ControlRow("##copy_row", {[&] { Text(TextVariant::Label, TextTone::Secondary, Word("ai.apps.copy")); }, [&] { CopyButton("##copy", text); }});
        CodeView("##text", text, lines * line_h + ImGui::GetStyle().FramePadding.y * 2 + ImGui::GetStyle().ScrollbarSize);
        Gap(tokens::SpaceMd);
        Paragraph(TextVariant::Label, TextTone::Secondary, Word("ai.apps.privacy"));
    });
}

}  // namespace boron::studio
