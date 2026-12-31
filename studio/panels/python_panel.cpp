#include "studio/panels/python_panel.h"

#include "core/scene_ops.h"
#include "core/text.h"
#include "core/training_check.h"
#include "studio/ui/components.h"

#include <algorithm>

namespace boron::studio {

using namespace ui;
using core::tr;

void PythonPanel::Add(AppConfigManager& config, const std::string& path) {
    error_.clear();
    // Looked at right away, because a wrong place should not end up in the settings. Takes a moment only.
    const auto info = core::LookAtPython(core::TrimName(path));
    if (!info) {
        error_ = tr("python_setup.not_working", {{"path", path}});
        return;
    }
    config.AddPython(info->path.string(), info->Ready());
    path_[0] = '\0';
    if (!info->Ready()) error_ = tr("python_setup.cannot_train", {{"version", info->version}, {"problem", core::ProblemText(*info)}});
}

void PythonPanel::OwnCopy(AppConfigManager& config, bool present) {
    auto& python = config.Python();
    if (!present) {
        const std::string problem = core::OwnPythonProblem();
        const bool busy = python.SettingUp();
        if (ChoiceRow("##own", {.title = tr("python_setup.own"), .value = tr("python_setup.torch_included"), .detail = tr("python_setup.own_about"),
                                .chip = busy ? tr("python_setup.setting_up") : problem.empty() ? tr("python_setup.not_set_up") : tr("python_setup.not_supported"), .tone = busy ? ChipTone::Blue : ChipTone::Neutral,
                                .disabled = busy || !problem.empty(), .tooltip = problem.empty() ? nullptr : problem.c_str()})) asking_ = true;
        if (const auto* progress = python.Progress()) {
            asking_ = false;
            const auto stage = progress->stage.load();
            const std::string what = stage == core::SetupStage::Python ? tr("python_setup.step.python") : stage == core::SetupStage::Packages ? tr("python_setup.step.packages") : tr("python_setup.step.trying");
            Gap(tokens::SpaceSm);
            ControlRow("##own_progress", {
                [&] { Text(TextVariant::Label, TextTone::Secondary, tr("python_setup.progress", {{"step", what}, {"size", core::DiskText(progress->bytes)}})); },
                [&] { if (Button((std::string(tr("common.cancel")) + "##own").c_str(), {.size = ButtonSize::Sm})) python.CancelSetUp(); }});
        } else if (asking_) {
            Gap(tokens::SpaceSm);
            Notice(NoticeTone::Warning, tr("python_setup.download_about", {{"python", core::kOwnPythonVersion}, {"torch", core::kOwnTorchVersion}, {"download", core::kOwnPythonDownload}, {"disk", core::kOwnPythonDisk}}));
            Gap(tokens::SpaceSm);
            ControlRow("##own_ask", {
                [&] {
                    if (Button(tr("python_setup.download"), {.variant = ButtonVariant::Primary, .size = ButtonSize::Sm})) {
                        asking_ = false;
                        python.SetUpOwn();
                    }
                },
                [&] { if (Button((std::string(tr("common.cancel")) + "##own").c_str(), {.size = ButtonSize::Sm})) asking_ = false; }});
        }
    }
    if (!python.OwnError().empty()) {
        Gap(tokens::SpaceSm);
        Notice(NoticeTone::Error, python.OwnError());
    }
}

void PythonPanel::Render(AppConfigManager& config, const std::function<void()>& browse) {
    config.UpdatePython();
    auto& python = config.Python();
    const auto& found = python.Found();
    const auto* active = python.Active();
    if (found.empty()) {
        Text(TextVariant::Label, TextTone::Secondary, python.Finding() ? tr("python_setup.finding") : tr("python_setup.not_found"));
        Gap(tokens::SpaceSm);
    }
    std::string choose;
    bool own_present = false;
    for (size_t i = 0; i < found.size(); ++i) {
        const auto& info = found[i];
        ChoiceRowProps row;
        const bool own = python.IsOwn(info);
        own_present = own_present || own;
        const std::string title = own ? std::string(tr("python_setup.own")) : "Python " + info.version;
        const std::string middle = (own ? "Python " + info.version + ", " : "") + (info.torch.empty() ? std::string(tr("python_setup.no_torch")) : "PyTorch " + info.torch);
        const std::string where = info.path.string();
        row.title = title;
        row.value = middle;
        row.detail = where;
        row.selected = &info == active;
        row.disabled = !info.Ready();
        const bool best = i == 0 && info.Ready();
        row.chip = !info.torch.empty() && info.Ready() ? (info.untested ? tr("python_setup.not_tested") : best ? tr("python_setup.recommended") : tr("python_setup.ready"))
                   : info.problem == core::PythonProblem::NoTorch ? tr("python_setup.torch_missing") : tr("python_setup.not_supported");
        row.tone = !info.Ready() ? ChipTone::Neutral : info.untested ? ChipTone::Amber : ChipTone::Green;
        const std::string problem = core::ProblemText(info);
        row.tooltip = !info.Ready() ? problem.c_str() : info.untested ? tr("python_setup.untested") : nullptr;
        if (ChoiceRow(("##python" + where).c_str(), row) && !row.selected) choose = where;
    }
    OwnCopy(config, own_present);
    if (!choose.empty()) config.ChoosePython(choose);

    Gap(tokens::SpaceSm);
    if (python.ChoiceLost()) {
        Notice(NoticeTone::Warning, tr("python_setup.lost", {{"path", python.chosen}}));
        Gap(tokens::SpaceSm);
    } else if (!active && !python.Finding()) {
        Notice(NoticeTone::Warning, tr("python_setup.needed"));
        Gap(tokens::SpaceSm);
    }
    if (active && !python.Testing()) {
        if (const auto* test = python.TestOf(active->path)) {
            Notice(test->error.empty() ? NoticeTone::Ok : NoticeTone::Error,
                   test->error.empty() ? tr("python_setup.works") : tr("python_setup.test_failed", {{"error", test->error}}));
            Gap(tokens::SpaceSm);
        }
    }
    if (!error_.empty()) {
        Notice(NoticeTone::Error, error_);
        Gap(tokens::SpaceSm);
    }
    ControlRow("##python_actions", {
        [&] {
            if (Button(python.Testing() ? tr("device.testing") : tr("python_setup.test"), {.variant = ButtonVariant::Primary, .size = ButtonSize::Sm, .disabled = !active || python.Testing(),
                       .tooltip = tr("python_setup.test_tip")})) python.Test(active->path);
        },
        [&] {
            if (Button(python.Finding() ? tr("python_setup.searching") : tr("python_setup.search_again"), {.size = ButtonSize::Sm, .disabled = python.Finding()})) {
                error_.clear();
                python.Find();
            }
        },
        [&] {
            const bool own = std::any_of(found.begin(), found.end(), [&](const auto& i) { return python.IsOwn(i); });
            if (own) {
                if (Button(tr("python_setup.remove"), {.size = ButtonSize::Sm, .disabled = python.Testing(), .tooltip = tr("python_setup.remove_tip")})) config.RemoveOwnPython();
            } else if (core::OwnPythonProblem().empty() && Button(tr("python_setup.set_up"), {.size = ButtonSize::Sm, .disabled = python.SettingUp() || asking_})) {
                asking_ = true;
            }
        },
        [&] { TextField("##python_path", tr("python_setup.path"), path_.data(), path_.size(), 300); },
        [&] { if (Button(tr("common.add"), {.size = ButtonSize::Sm, .disabled = path_[0] == '\0'})) Add(config, path_.data()); },
        [&] { if (browse && Button((std::string(tr("common.browse")) + "##python").c_str(), {.size = ButtonSize::Sm})) browse(); }});
}

}  // namespace boron::studio
