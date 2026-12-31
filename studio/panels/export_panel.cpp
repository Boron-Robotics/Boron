#include "studio/panels/export_panel.h"

#include "core/file_names.h"
#include "core/text.h"
#include "studio/file_dialogs.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>

namespace boron::studio {

using namespace ui;
using core::tr;
namespace fs = std::filesystem;

namespace {

constexpr float kModalWidth = 760.0f;

void SectionTitle(std::string_view text) {
    Text(TextVariant::CardTitle, TextTone::Secondary, ToUppercaseAscii(text));
}

std::string SizeLabel(std::uintmax_t bytes) {
    char buf[32];
    if (bytes < 1024) std::snprintf(buf, sizeof(buf), "%d B", static_cast<int>(bytes));
    else if (bytes < 1024 * 1024) std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    else std::snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    return buf;
}

std::string FolderLabel(const fs::path& dir) {
    std::error_code ec;
    int files = 0;
    std::uintmax_t bytes = 0;
    for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code fec;
        if (it->is_regular_file(fec)) {
            ++files;
            bytes += it->file_size(fec);
        }
    }
    return tr("package.files", {{"count", files}, {"size", SizeLabel(bytes)}});
}

void TreeLine(const char* name, const std::string& size, const char* note) {
    Text(TextVariant::MonoValue, std::string("  ") + name);
    ImGui::SameLine(170);
    Text(TextVariant::MonoValue, TextTone::Secondary, size);
    ImGui::SameLine(320);
    Text(TextVariant::MonoValue, TextTone::Disabled, note);
}

void FolderTree(const Editor& ed) {
    const fs::path dir = ed.project.project_dir;
    const auto file = [&](const char* name) {
        std::error_code ec;
        const auto n = fs::file_size(dir / name, ec);
        return ec ? std::string(tr("package.not_saved")) : SizeLabel(n);
    };
    const std::string terrain = tr("package.terrain", {{"width", ed.project.terrain_width}, {"height", ed.project.terrain_height}});
    CardBox("##tree", "", [&] {
        Text(TextVariant::MonoValue, dir.filename().string() + "/");
        TreeLine(core::file_names::kProject, file(core::file_names::kProject), tr("package.project"));
        TreeLine(core::file_names::kTerrain, file(core::file_names::kTerrain), terrain.c_str());
        TreeLine((std::string(core::file_names::kAssets) + "/").c_str(), FolderLabel(dir / core::file_names::kAssets), tr("package.assets"));
        TreeLine((std::string(core::file_names::kCheckpoints) + "/").c_str(), FolderLabel(dir / core::file_names::kCheckpoints), tr("package.checkpoints"));
        TreeLine((std::string(core::file_names::kExports) + "/").c_str(), FolderLabel(dir / core::file_names::kExports), tr("package.exports"));
    });
}

// Returns true when the action button is pressed. `unavailable` disables it and says why.
bool ExportCard(const char* id, const char* title, const char* text, const char* button, float width,
                ButtonVariant variant, const char* unavailable = nullptr) {
    bool clicked = false;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, tokens::BgElevated);
    ImGui::PushStyleColor(ImGuiCol_Border, tokens::Border);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(11, 11));
    ImGui::BeginChild(id, ImVec2(width, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
    Text(TextVariant::HeadingSm, title);
    Text(TextVariant::Label, TextTone::Secondary, unavailable ? unavailable : text);
    clicked = Button(button, {.variant = variant, .size = ButtonSize::Sm, .disabled = unavailable != nullptr});
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    return clicked;
}

bool ReuseRow(const char* id, const char* title, std::initializer_list<const char*> chips, ChipTone tone) {
    ImGui::PushID(id);
    bool clicked = false;
    CardBox("##reuse", "", [&] {
        const float width = ImGui::GetContentRegionAvail().x;
        Text(TextVariant::HeadingSm, title);
        ImGui::SameLine(width - 62);
        clicked = Button(tr("package.browse"), {.size = ButtonSize::Sm});
        bool first = true;
        for (const char* chip : chips) {
            if (!first) ImGui::SameLine(0, tokens::SpaceXs);
            first = false;
            Chip(chip, tone);
        }
    });
    ImGui::PopID();
    return clicked;
}

}  // namespace

void RenderExportModal(Editor& ed, bool* open, bool trained, const ExportActions& actions) {
    if (!*open) return;
    const bool dirty = ed.Dirty();
    ModalCard("##export_modal", tr("package.title"), open, kModalWidth,
        [&] {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(tokens::SpaceMd, 7));
            SectionTitle(tr("package.section_folder"));
            FolderTree(ed);
            if (Button(tr("common.save_project"), {.variant = ButtonVariant::Primary, .size = ButtonSize::Sm})) ed.Save();
            ImGui::SameLine();
            if (Button(tr("common.open_folder"), {.size = ButtonSize::Sm})) {
                if (const std::string error = ShowFolder(ed.project.project_dir); !error.empty()) ed.toast.Show(tr("error.could_not_open_folder", {{"error", error}}), 5.0f);
            }

            Gap(3);
            SectionTitle(tr("package.section_export"));
            const float third = (ImGui::GetContentRegionAvail().x - 16) / 3;
            if (ExportCard("##brn", tr("package.studio"), tr("package.studio_about"), tr("package.export_brn"),
                           third, ButtonVariant::Primary) && actions.export_brn) {
                actions.export_brn();
            }
            ImGui::SameLine();
            if (ExportCard("##mjz", tr("package.mujoco"), tr("package.mujoco_about"), tr("package.export_mjz"), third,
                           ButtonVariant::Secondary) && actions.export_mjz) {
                actions.export_mjz();
            }
            ImGui::SameLine();
            if (ExportCard("##brain", tr("package.brain"), tr("package.brain_about"), tr("export_brain.title"), third,
                           ButtonVariant::Secondary, trained ? nullptr : tr("package.train_first")) && actions.export_brain) {
                *open = false;  // one window at a time
                ImGui::CloseCurrentPopup();
                actions.export_brain();
            }

            Gap(3);
            SectionTitle(tr("package.section_reuse"));
            if (ReuseRow("env", tr("package.import_environment"), {tr("entity.terrain"), tr("package.obstacles"), tr("field.wind"), tr("entity.triggers")},
                         ChipTone::Teal) && actions.import_environment) {
                actions.import_environment();
            }
            if (ReuseRow("rig", tr("package.import_robot"), {tr("entity.parts"), tr("entity.engine"), tr("entity.sensor")},
                         ChipTone::Orange) && actions.import_robot) {
                actions.import_robot();
            }
            Text(TextVariant::Label, TextTone::Disabled, tr("package.replaces"));
            ImGui::PopStyleVar();
        },
        [&] {
            Chip(dirty ? tr("common.unsaved") : tr("common.saved"), dirty ? ChipTone::Amber : ChipTone::Green);
            ImGui::SameLine(kModalWidth - 72);
            if (Button(tr("package.done"), {.variant = ButtonVariant::Primary})) {
                *open = false;
                ImGui::CloseCurrentPopup();
            }
        });
}

}  // namespace boron::studio
