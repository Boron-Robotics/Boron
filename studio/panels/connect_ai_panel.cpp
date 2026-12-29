#include "studio/panels/connect_ai_panel.h"

#include "core/text.h"
#include "studio/agent/ai_connection.h"
#include "studio/ui/components.h"

#include <algorithm>
#include <vector>

namespace boron::studio {

using namespace ui;
using core::Say;
using core::Word;

void ConnectAiPanel::Open(agent::Connector& ai) {
    open_ = true;
    const auto* current = ai.Current();
    Choose(ai, current ? *current : agent::Providers().front());
}

void ConnectAiPanel::ForgetTyped() { key_.fill('\0'); }

void ConnectAiPanel::Choose(agent::Connector& ai, const agent::Provider& p) {
    if (shown_ != &p) ForgetTyped();
    shown_ = &p;
    ai.StopChecking();
    ai.ForgetProblem();
    ai.Use(p);
    if (ai.AccountOf(p) && ai.Models(p).empty()) ai.LoadModels(p);
}

void ConnectAiPanel::Render(agent::Connector& ai, const std::function<void(const char*)>& open_page) {
    if (!open_) return;
    ModalCard("##connect_ai", Word("ai.connect.title"), &open_, 560, [&] {
        Paragraph(TextVariant::Body, TextTone::Secondary, Word("ai.connect.about"));
        Gap(tokens::SpaceMd);
        const agent::Provider* clicked = nullptr;
        for (const auto& p : agent::Providers()) {
            const auto* account = ai.AccountOf(p);
            const std::string detail = !account ? std::string(p.company)
                                       : account->key_end.empty() ? account->model_name
                                                                  : Say("ai.connect.with", {{"model", account->model_name}, {"end", account->key_end}});
            if (ChoiceRow((std::string("##") + p.id).c_str(), {.title = p.name, .value = {}, .detail = detail,
                                                               .chip = !account ? Word("ai.connect.no") : ai.Current() == &p ? Word("ai.connect.answers") : Word("ai.connect.yes"),
                                                               .tone = account ? ChipTone::Green : ChipTone::Neutral, .selected = shown_ == &p})) clicked = &p;
        }
        if (clicked) Choose(ai, *clicked);
        Gap(tokens::SpaceMd);
        if (ai.AccountOf(*shown_)) RenderAccount(ai);
        else RenderKey(ai, open_page);
        if (ai.LastProblem() && ai.ProblemOf() == shown_) {
            Gap(tokens::SpaceMd);
            Notice(NoticeTone::Error, ProblemText(ai.LastProblem(), shown_));
        }
        Gap(tokens::SpaceMd);
        const auto* account = ai.AccountOf(*shown_);
        std::string privacy = Say("ai.connect.privacy", {{"company", shown_->company}});
        if (!account || !account->until_closed) privacy += " " + Say("ai.connect.kept", {{"store", StorageName()}});
        Paragraph(TextVariant::Label, TextTone::Secondary, privacy);
    });
    if (!open_) {
        ForgetTyped();
        ai.StopChecking();
    }
}

void ConnectAiPanel::RenderKey(agent::Connector& ai, const std::function<void(const char*)>& open_page) {
    const bool busy = ai.Busy() == shown_;
    bool entered = false;
    ControlRow("##key_row", {
        [&] {
            SecretField("##key", Say("ai.connect.paste", {{"company", shown_->company}}).c_str(), key_.data(), key_.size(), 320);
            entered = ImGui::IsItemDeactivated() && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false));
        },
        [&] {
            if (busy) {
                if (Button(Word("common.cancel"), {.size = ButtonSize::Sm})) ai.StopChecking();
            } else if (Button(Word("ai.connect.connect"), {.variant = ButtonVariant::Primary, .size = ButtonSize::Sm, .disabled = key_[0] == '\0'})) {
                ai.Connect(*shown_, key_.data());
            }
        },
        [&] { if (Button(Word("ai.connect.get_key"), {.size = ButtonSize::Sm, .tooltip = shown_->key_page})) open_page(shown_->key_page); }});
    if (entered && !busy && key_[0] != '\0') ai.Connect(*shown_, key_.data());
    if (busy) {
        Gap(tokens::SpaceSm);
        Text(TextVariant::Label, TextTone::Secondary, Say("ai.connect.checking", {{"company", shown_->company}}));
    }
}

void ConnectAiPanel::RenderAccount(agent::Connector& ai) {
    ForgetTyped();  // it is in the storage now
    const auto& models = ai.Models(*shown_);
    const auto& account = *ai.AccountOf(*shown_);
    if (models.empty()) {
        // With a way to try again, when that did not work.
        if (ai.Busy() == shown_) Text(TextVariant::Label, TextTone::Secondary, Word("ai.connect.loading"));
        else if (Button(Word("ai.connect.load"), {.size = ButtonSize::Sm})) ai.LoadModels(*shown_);
    } else {
        std::vector<const char*> names;
        for (const auto& m : models) names.push_back(m.name.c_str());
        int at = static_cast<int>(std::find_if(models.begin(), models.end(), [&](const auto& m) { return m.id == account.model; }) - models.begin());
        if (PropertySelect("##model", Word("ai.connect.model"), &at, names, 300) && at >= 0 && at < static_cast<int>(models.size())) ai.SetModel(*shown_, models[static_cast<size_t>(at)]);
    }
    Gap(tokens::SpaceSm);
    if (account.until_closed) {
        Notice(NoticeTone::Warning, Word("ai.connect.until_closed"));
        Gap(tokens::SpaceSm);
    }
    if (Button(Word("ai.connect.disconnect"), {.size = ButtonSize::Sm, .tooltip = Say("ai.connect.disconnect_tip", {{"store", StorageName()}}).c_str()})) ai.Disconnect(*shown_);
}

}  // namespace boron::studio
