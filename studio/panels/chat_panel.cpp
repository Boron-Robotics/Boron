#include "studio/panels/chat_panel.h"

#include "core/text.h"
#include "studio/ui/chat.h"
#include "studio/ui/rich_text.h"

#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace boron::studio {

using namespace ui;
using core::Say;
using core::Word;

namespace {

const char* HintFor(AgentScreen screen) {
    switch (screen) {
        case AgentScreen::Scene: return Word("ai.hint.scene");
        case AgentScreen::Blueprint: return Word("ai.hint.blueprint");
        case AgentScreen::Preview: return Word("ai.hint.preview");
        case AgentScreen::Train: break;
    }
    return Word("ai.hint.train");
}

std::array<const char*, 3> IdeasFor(AgentScreen screen) {
    switch (screen) {
        case AgentScreen::Scene: return {Word("ai.idea.scene_explain"), Word("ai.idea.scene_missing"), Word("ai.idea.scene_next")};
        case AgentScreen::Blueprint: return {Word("ai.idea.blueprint_explain"), Word("ai.idea.blueprint_size"), Word("ai.idea.blueprint_unused")};
        case AgentScreen::Preview: return {Word("ai.idea.preview_explain"), Word("ai.idea.preview_wrong"), Word("ai.idea.preview_try")};
        case AgentScreen::Train: break;
    }
    return {Word("ai.idea.train_explain"), Word("ai.idea.train_better"), Word("ai.idea.train_long")};
}

struct ChangeLook {
    const char* status;
    ChipTone tone;
    const char *action, *action_all;
};
ChangeLook LookOf(AgentChanges::State state) {
    switch (state) {
        case AgentChanges::State::Done: return {Word("ai.change.done"), ChipTone::Green, Word("menu.undo"), Word("ai.change.undo_all")};
        case AgentChanges::State::Undone: return {Word("ai.change.undone"), ChipTone::Neutral, Word("menu.redo"), Word("ai.change.redo_all")};
        case AgentChanges::State::Suggested: return {Word("ai.change.suggested"), ChipTone::Amber, Word("ai.change.apply"), Word("ai.change.apply_all")};
        case AgentChanges::State::Applied: break;
    }
    return {Word("ai.change.applied"), ChipTone::Green, Word("menu.undo"), Word("ai.change.undo_all")};
}

// One row for each, and one button for all of them, on the last. Returns true when it is clicked.
bool ChangeRows(const AgentChanges& changes) {
    const ChangeLook look = LookOf(changes.state);
    bool clicked = false;
    for (size_t i = 0; i < changes.texts.size(); ++i) {
        const bool last = i + 1 == changes.texts.size();
        ImGui::PushID(static_cast<int>(i));
        clicked |= ChangeRow("##change", {.text = changes.texts[i], .status = look.status, .tone = look.tone,
                                          .action = !last ? nullptr : changes.texts.size() > 1 ? look.action_all : look.action,
                                          .disabled = changes.can_set ? nullptr : Word("ai.change.too_late")});
        ImGui::PopID();
    }
    return clicked;
}

// An answer as text, with what it changed.
std::string AllOf(const ChatMessage& m) {
    std::string out = m.text;
    for (const auto& change : m.changes.texts) out += (out.empty() ? "- " : "\n- ") + change;
    return out;
}

}  // namespace

void ChatPanel::Send(const std::string& question, const AgentView& view) {
    if (!talk_.Who().CanAnswer(question)) {  // what was typed stays there until someone can
        if (question.find_first_not_of(" \n\t") == std::string::npos) return;
        prompt_.SetText(question);
        return connect_();
    }
    if (!talk_.Ask(question, view)) return;
    prompt_.SetText("");
    prompt_.Focus();
}

void ChatPanel::Render(const AgentView& view) {
    key_focus_ = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
    const ImVec2 room = ImGui::GetContentRegionAvail();
    // A column in the middle, as wide as text reads well, that never touches the scrollbar.
    const float width = std::floor(std::min(room.x - (tokens::SpaceMd + tokens::ScrollbarWidth) * 2, tokens::ReadingWidth)), left = std::floor((room.x - width) * 0.5f);
    const float prompt_h = ChipSize("A").y + tokens::SpaceSm + prompt_.Height(width - ButtonWidth(Word("ai.send")) - tokens::SpaceSm) + tokens::SpaceMd * 2;

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(tokens::SpaceSm, tokens::SpaceMd));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, tokens::SpaceMd));
    ImGui::BeginChild("##messages", ImVec2(room.x, std::max(1.0f, room.y - prompt_h)), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    ImGui::SetCursorPosX(left);
    ImGui::BeginChild("##column", ImVec2(width, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollWithMouse);
    if (talk_.Messages().empty()) RenderEmpty(view);
    else RenderMessages();
    ImGui::EndChild();
    // To the last question, so that its answer reads from the start. Again when the chat was moved.
    const size_t said = talk_.Messages().size() * 2 + (talk_.Thinking() ? 1 : 0);
    if (said != shown_ || window_ != ImGui::GetCurrentWindowRead()->ID) scroll_ = 3;
    if (scroll_ > 0 && scroll_--) ImGui::SetScrollY(question_y_);
    shown_ = said;
    window_ = ImGui::GetCurrentWindowRead()->ID;
    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::SetCursorPos(ImVec2(left, room.y - prompt_h + tokens::SpaceSm));
    ImGui::BeginGroup();
    RenderPrompt(view, width);
    ImGui::EndGroup();
}

void ChatPanel::RenderEmpty(const AgentView& view) {
    const auto who = talk_.Who().Who();
    Paragraph(TextVariant::Body, TextTone::Secondary, who.name.empty() ? Word("ai.welcome_alone") : Word("ai.welcome"));
    if (who.name.empty()) {
        ControlRow("##ways", {[&] { if (Button(Word("ai.connect.title"), {.variant = ButtonVariant::Primary})) connect_(); },
                              [&] { if (Button(Word("ai.apps.title"), {.tooltip = Word("ai.apps.tip")})) apps_.open(); }});
        return;
    }
    Paragraph(TextVariant::Label, TextTone::Secondary, Say("ai.goes_to", {{"company", who.company}}));
    WrapLayout ideas(tokens::SpaceSm);
    for (const char* idea : IdeasFor(view.screen)) {
        ideas.Next(ButtonWidth(idea));
        if (Button(idea)) Send(idea, view);
    }
}

void ChatPanel::RenderMessages() {
    int i = 0;
    ChatMessage* toggled = nullptr;  // after drawing, as that can add an answer
    std::string from;  // of the message before
    for (auto& m : talk_.Messages()) {
        ImGui::PushID(i++);
        if (m.mine) {
            question_y_ = ImGui::GetCursorPosY();
            UserBubble("##mine", m.text);
        } else if (!m.from.empty()) {
            question_y_ = ImGui::GetCursorPosY();
            if (m.from != from) Text(TextVariant::Label, TextTone::Secondary, Say("ai.from", {{"app", m.from}}));
            if (ChangeRows(m.changes)) toggled = &m;
        } else {
            if (!m.text.empty()) RichText(m.text);
            if (ChangeRows(m.changes)) toggled = &m;
            CopyButton("##copy", AllOf(m));
        }
        from = m.from;
        ImGui::PopID();
    }
    if (toggled) talk_.Toggle(*toggled);
    if (talk_.Thinking()) {
        const std::string doing = talk_.Who().Doing();
        Text(TextVariant::Body, TextTone::Secondary, doing.empty() ? Word("ai.thinking") : doing.c_str());
    }
}

void ChatPanel::RenderPrompt(const AgentView& view, float width) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float chip_h = ChipSize("A").y;
    const std::string_view sees = Word("ai.sees");
    ImGui::SetCursorScreenPos(ImVec2(at.x, std::floor(at.y + (chip_h - MeasureText(TextVariant::Label, sees).y) * 0.5f)));
    Text(TextVariant::Label, TextTone::Secondary, sees);
    float x = at.x + MeasureText(TextVariant::Label, sees).x + tokens::SpaceSm;
    float end = at.x + width;
    // Who answers, which is also the way to change that.
    const auto who = talk_.Who().Who();
    if (!who.name.empty() || !talk_.Messages().empty()) {  // before the first message there is a button for it
        const std::string shown = who.name.empty() ? Word("ai.connect.title") : FitBothEnds(TextVariant::MonoChip, who.model, width * 0.4f);
        end -= ChipSize(shown).x;
        ImGui::SetCursorScreenPos(ImVec2(end, at.y));
        if (Chip(shown, who.name.empty() ? ChipTone::Amber : ChipTone::Blue, true)) connect_();
        if (ImGui::IsItemHovered()) Tooltip(who.name.empty() ? Word("ai.connect.tip") : Say("ai.connect.answers_tip", {{"name", who.name}}).c_str());
        end -= tokens::SpaceSm;
    }
    for (const auto& name : view.sees) {
        if (end - x < ChipSize("Ag...").x) break;
        const std::string shown = FitBothEnds(TextVariant::MonoChip, name, end - x - (ChipSize("A").x - MeasureText(TextVariant::MonoChip, "A").x));
        ImGui::SetCursorScreenPos(ImVec2(x, at.y));
        Chip(shown);
        x += ChipSize(shown).x + tokens::SpaceXs;
    }

    // One button in the same place, whatever it does now.
    const float button_w = std::max(ButtonWidth(Word("ai.send")), ButtonWidth(Word("ai.stop")));
    const float y = at.y + chip_h + tokens::SpaceSm;
    ImGui::SetCursorScreenPos(ImVec2(at.x, y));
    const bool sent = prompt_.Render("##prompt", HintFor(view.screen), width - button_w - tokens::SpaceSm);
    const float bottom = ImGui::GetItemRectMax().y;
    ImGui::SetCursorScreenPos(ImVec2(at.x + width - button_w, bottom - ImGui::GetFrameHeight()));
    if (talk_.Thinking()) {
        if (Button(Word("ai.stop"), {.width = button_w, .height = ImGui::GetFrameHeight()})) talk_.Stop();
    } else if (Button(Word("ai.send"), {.variant = ButtonVariant::Primary, .width = button_w, .height = ImGui::GetFrameHeight(), .tooltip = Word("ai.send_tip")}) || sent) {
        Send(prompt_.Text(), view);
    }
    if (sent) prompt_.Focus();  // Enter ended typing
}

void ChatPanel::RenderTools(const BarArea& bar) {
    const char *start_over = Word("ai.new"), *connect = Word("ai.apps.title");
    const float button_y = bar.CenterY(MeasureText(TextVariant::Control, start_over).y + 6);
    float x = bar.min.x;
    const float end = bar.min.x + bar.width;
    if (!talk_.Messages().empty() && x + ButtonWidth(start_over, ButtonSize::Sm) <= end) {
        ImGui::SetCursorScreenPos(ImVec2(x, button_y));
        if (Button(start_over, {.size = ButtonSize::Sm, .tooltip = Word("ai.new_tip")})) {
            talk_.StartOver();
            prompt_.Focus();
        }
        x += ButtonWidth(start_over, ButtonSize::Sm) + tokens::SpaceSm;
    }
    const auto apps = apps_.connected();
    if (apps.empty()) {
        const bool below = talk_.Messages().empty() && talk_.Who().Who().name.empty();  // there is one in the empty chat
        if (below || x + ButtonWidth(connect, ButtonSize::Sm) > end) return;
        ImGui::SetCursorScreenPos(ImVec2(x, button_y));
        if (Button(connect, {.size = ButtonSize::Sm, .tooltip = Word("ai.apps.tip")})) apps_.open();
        return;
    }
    const std::string label = apps.size() == 1 ? apps.front() : Say("ai.apps.count", {{"count", apps.size()}});
    if (x + ChipSize(label).x > end) return;
    ImGui::SetCursorScreenPos(ImVec2(x, bar.CenterY(ChipSize(label).y)));
    if (Chip(label, ChipTone::Green, true)) apps_.open();
    if (ImGui::IsItemHovered()) Tooltip(Word("ai.apps.connected_tip"));
}

bool ChatPanel::RenderLine(AgentScreen screen) {
    const ImVec2 at = ImGui::GetCursorScreenPos(), room = ImGui::GetContentRegionAvail();
    const float h = MeasureText(TextVariant::Body, "Ag").y + tokens::SpaceSm * 2;
    ImGui::SetCursorScreenPos(ImVec2(at.x + tokens::SpaceMd, std::floor(at.y + (room.y - h) * 0.5f)));
    // What was typed before it was closed stays in sight.
    const std::string draft = prompt_.Text();
    return PromptButton("##open", "robot", draft.empty() ? HintFor(screen) : draft.substr(0, draft.find('\n')), room.x - tokens::SpaceMd * 2);
}

DockPanel AiChatPanel(ChatPanel& chat, std::function<AgentView()> view, std::function<void()> open) {
    return {
        .id = kChatPanel,
        .title = Word("ai.title"),
        .at_first = {DockPlace::Bottom, false},
        .moves = true,
        .render = [&chat, view] { chat.Render(view()); },
        .tools = [&chat](const BarArea& bar) { chat.RenderTools(bar); },
        .line = [&chat, view, open = std::move(open)] { if (chat.RenderLine(view().screen)) open(); },
        .has_keys = [&chat] { return chat.HasKeyFocus(); },
    };
}

}  // namespace boron::studio
