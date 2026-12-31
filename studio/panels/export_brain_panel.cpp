#include "studio/panels/export_brain_panel.h"

#include "core/disk_check.h"
#include "core/training_check.h"
#include "core/graph.h"
#include "core/text.h"
#include "core/units.h"
#include "studio/file_dialogs.h"
#include "studio/ui/components.h"

#include <algorithm>

namespace boron::studio {

using namespace ui;
using core::tr;
using core::OnnxFile;

void ExportBrainPanel::Open(const Editor& ed) {
    open_ = true;
    show_powers_ = false;
    exporter_.Cancel();
    choice_.Refresh(ed.project, true);
}

void ExportBrainPanel::Start(const Editor& ed, AppConfigManager& config) {
    const core::BrainFile* brain = choice_.Chosen();
    const core::BrainNet* net = choice_.Net(ed, config.TrainingsDir());
    const auto* python = config.Python().Active();
    if (!brain || !net || !python) return;
    exported_revision_ = ed.Revision();
    exporter_.Start(net->robot, python->path, brain->file, *net);
}

std::string SafePowerText(const core::ProjectData& p) {
    int all = 0, on = 0;
    for (const auto* e : core::NetworkEngines(p)) {
        if (core::GoesToPosition(*e)) continue;  // it stays where it is
        ++all;
        on += e->safe_power != 0;
    }
    if (all == 0) return tr("export_brain.power.servos");
    if (on == 0) return tr(all == 1 ? "export_brain.power.one_off" : "export_brain.power.all_off");
    if (on == all) return tr(all == 1 ? "export_brain.power.one_on" : "export_brain.power.all_on");
    return tr("export_brain.power.some_on", {{"count", on}, {"all", all}});
}

void ExportBrainPanel::SafePowers(Editor& ed, const core::BrainNet& net) {
    ControlRow("##safe", {
        [&] { Text(TextVariant::Label, tr("export_brain.power.if_fails", {{"power", SafePowerText(net.robot)}})); },
        [&] { if (Button(show_powers_ ? tr("common.hide") : tr("export_brain.power.change"), {.size = ButtonSize::Sm})) show_powers_ = !show_powers_; },
    });
    if (!show_powers_) return;
    Gap(tokens::SpaceXs);
    CardBox("##powers", tr("export_brain.power.title"), [&] {
        Paragraph(TextVariant::Label, TextTone::Secondary, tr("export_brain.power.about"));
        Gap(tokens::SpaceXs);
        const auto controlled = core::NetworkEngines(net.robot);
        for (auto& e : ed.project.engines) {
            if (std::none_of(controlled.begin(), controlled.end(), [&](const auto* c) { return c->id == e.id && !core::GoesToPosition(*c); })) continue;
            ImGui::PushID(e.id.c_str());
            const auto [lo, hi] = core::SafePowerLimits(e);
            if (PropertyNumber("##power", e.name, &e.safe_power, {.min = lo, .max = hi, .slider_min = lo, .slider_max = hi, .unit = core::unit::kPercent})) ed.Changed();
            ImGui::PopID();
        }
    });
}

void ExportBrainPanel::Outcome(Editor& ed) {
    if (const std::string error = exporter_.Error(); !error.empty()) {
        Notice(NoticeTone::Error, tr("export_brain.failed", {{"error", error}}));
        return;
    }
    const auto* made = exporter_.Result();
    if (!made) return;
    Notice(NoticeTone::Ok, made->onnx == OnnxFile::Checked ? tr("export_brain.done") : tr("export_brain.done_torch"));
    Gap(tokens::SpaceXs);
    PropertyValue(tr("field.folder"), "exports/" + made->folder.filename().string());
    PropertyValue("PyTorch", tr("export_brain.checked"), tokens::Success);
    if (made->onnx == OnnxFile::Checked) PropertyValue("ONNX", tr("export_brain.checked"), tokens::Success);
    else PropertyValue("ONNX", made->onnx == OnnxFile::Unchecked ? tr("export_brain.not_checked") : tr("export_brain.left_out"), tokens::Warning);
    Gap(tokens::SpaceXs);
    if (made->onnx == OnnxFile::Unchecked) {
        Paragraph(TextVariant::Label, TextTone::Secondary, tr("export_brain.onnx_unchecked"));
        Gap(tokens::SpaceXs);
    } else if (!made->HasOnnx()) {
        Paragraph(TextVariant::Label, TextTone::Secondary, tr("export_brain.onnx_differs"));
        Gap(tokens::SpaceXs);
    }
    if (made->disk_free && made->disk_free < core::kGoodDisk) {
        Notice(NoticeTone::Warning, tr("training.check.little_disk", {{"free", core::DiskText(made->disk_free)}}));
        Gap(tokens::SpaceXs);
    }
    if (Button(tr("common.open_folder"), {.size = ButtonSize::Sm})) {
        if (const std::string error = ShowFolder(made->folder); !error.empty()) ed.toast.Show(tr("error.could_not_open_folder", {{"error", error}}), 5.0f);
    }
}

void ExportBrainPanel::Render(Editor& ed, AppConfigManager& config) {
    if (!open_) return;
    choice_.Refresh(ed.project);
    const core::BrainNet* net = choice_.Net(ed, config.TrainingsDir());
    const bool running = exporter_.Running(), python = config.Python().Active() != nullptr;
    if (!running && exported_revision_ != ed.Revision()) exporter_.Cancel();  // the files no longer match the robot
    ModalCard("##export_brain", tr("export_brain.title"), &open_, 620, [&] {
        if (choice_.All().empty()) {
            Notice(NoticeTone::Warning, tr("common.none_trained"));
            return;
        }
        ImGui::BeginDisabled(running);
        if (choice_.Select("##brain")) exporter_.Cancel();
        Gap(tokens::SpaceXs);
        if (net) SafePowers(ed, *net);
        else if (!choice_.CanConnect()) Notice(NoticeTone::Error, choice_.Problem());
        else if (NoticeButton("##problem", NoticeTone::Error, choice_.Problem(), tr("connect_brain.open_from_error"))) choice_.Connect(ed, config.TrainingsDir(), connect_);
        ImGui::EndDisabled();
        connect_.Render(ed);
        if (connect_.TakeConnected()) {
            choice_.Recheck();  // `net` is of no use any more
            return;
        }
        if (!net) return;
        Gap(tokens::SpaceXs);
        if (!python) {
            pythons_.Render(config, nullptr);
            Gap(tokens::SpaceXs);
        }
        Notice(NoticeTone::Warning, tr("export_brain.careful"));
        Gap(tokens::SpaceXs);
        if (running) Text(TextVariant::Label, TextTone::Secondary, tr("export_brain.running"));
        else Outcome(ed);
    }, [&] {
        if (Button(exporter_.Result() ? tr("export_brain.again") : tr("export_brain.title"), {.variant = ButtonVariant::Primary, .disabled = running || !net || !python})) Start(ed, config);
        ImGui::SameLine(0, tokens::SpaceSm);
        if (Button(running ? tr("common.cancel") : tr("common.close"))) {
            if (running) {
                exporter_.Cancel();
            } else {
                open_ = false;
                ImGui::CloseCurrentPopup();
            }
        }
    });
    if (!open_) exporter_.Cancel();
}

}  // namespace boron::studio
