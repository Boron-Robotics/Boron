#include "studio/panels/connect_apps_panel.h"

#include "core/text.h"
#include "studio/ui/chat.h"
#include "studio/ui/components.h"

#include <nlohmann/json.hpp>

namespace boron::studio {

using namespace ui;
using core::tr;

namespace {

// Text to copy, with what to do with it above.
void ToCopy(const char* id, const char* about, const std::string& text) {
    ImGui::PushID(id);
    Paragraph(TextVariant::Body, TextTone::Secondary, about);
    Gap(tokens::SpaceSm);
    CodeView("##text", text);
    ControlRow("##copy_row", {[&] { Text(TextVariant::Label, TextTone::Secondary, tr("ai.apps.copy")); }, [&] { CopyButton("##copy", text); }});
    ImGui::PopID();
}

}  // namespace

std::string SettingsForApps(const std::string& program) {
    const nlohmann::ordered_json settings = {{"mcpServers", {{"boron", {{"command", program}}}}}};
    return settings.dump(2, ' ', false, nlohmann::ordered_json::error_handler_t::replace);
}

void ConnectAppsPanel::Render(AppConfigManager& config) {
    if (!open_) return;
    ModalCard("##connect_apps", tr("ai.apps.title"), &open_, 620, [&] {
        Paragraph(TextVariant::Body, TextTone::Secondary, tr("ai.apps.about"));
        Gap(tokens::SpaceMd);
        bool allowed = config.AppsAllowed();
        if (PropertyToggle("##allow", tr("ai.apps.allow"), &allowed)) failed_ = !config.AllowApps(allowed);
        Gap(tokens::SpaceSm);
        if (failed_) {
            Notice(NoticeTone::Error, tr("ai.apps.failed"));
        } else if (const auto apps = config.Apps().Apps(); !apps.empty()) {
            WrapLayout chips(tokens::SpaceSm);
            for (const auto& app : apps) {
                const std::string label = tr("ai.apps.connected", {{"app", app}});
                chips.Next(ChipSize(label).x);
                Chip(label, ChipTone::Green);
            }
        } else {
            Paragraph(TextVariant::Label, TextTone::Secondary, allowed ? tr("ai.apps.nobody") : tr("ai.apps.off"));
        }
        Gap(tokens::SpaceLg);

        Text(TextVariant::HeadingSm, TextTone::Primary, tr("ai.apps.add"));
        Gap(tokens::SpaceSm);
        const std::string program = ProgramFile("boron_mcp").string();
        ToCopy("settings", tr("ai.apps.settings"), SettingsForApps(program));
        Gap(tokens::SpaceMd);
        ToCopy("command", tr("ai.apps.command"), program);
        Gap(tokens::SpaceSm);
        Paragraph(TextVariant::Label, TextTone::Secondary, tr("ai.apps.moved"));
        Gap(tokens::SpaceMd);
        Paragraph(TextVariant::Label, TextTone::Secondary, tr("ai.apps.privacy"));
    });
}

}  // namespace boron::studio
