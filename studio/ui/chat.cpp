#include "studio/ui/chat.h"

#include "core/text.h"
#include "studio/ui/components.h"
#include "studio/ui/icons.h"

#include <algorithm>
#include <cmath>

namespace boron::studio::ui {

void CopyButton(const char* id, const std::string& text) {
    constexpr float kShownFor = 1.5f;  // seconds
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(kCopyButtonSize, kCopyButtonSize));
    const bool hovered = ImGui::IsItemHovered();
    float& until = *ImGui::GetStateStorage()->GetFloatRef(ImGui::GetItemID());
    const float now = static_cast<float>(ImGui::GetTime());
    if (clicked) {
        ImGui::SetClipboardText(text.c_str());
        until = now + kShownFor;
    }
    const bool copied = now < until;
    if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + kCopyButtonSize, at.y + kCopyButtonSize), ToImU32(tokens::BgHover), tokens::RadiusSm);
    }
    if (hovered || copied) Tooltip(copied ? core::Word("ai.copied") : core::Word("menu.copy"));
    DrawIcon(ImGui::GetWindowDrawList(), "box-multiple", ImVec2(at.x + kCopyButtonSize * 0.5f, at.y + kCopyButtonSize * 0.5f), 14, copied ? tokens::Success : hovered ? tokens::TextPrimary : tokens::TextSecondary);
}

void UserBubble(const char* id, const std::string& text) {
    constexpr float kWidest = 0.85f;  // of the room, so that it is clearly at one side
    const float room = ImGui::GetContentRegionAvail().x, wrap = room * kWidest - tokens::SpaceLg * 2;
    ImFont* font = ResolveFont(TextVariant::Body);
    const float size = FontHeight(TextVariant::Body);
    const ImVec2 text_size = font->CalcTextSizeA(size, FLT_MAX, wrap, text.data(), text.data() + text.size());
    const ImVec2 box(std::ceil(text_size.x) + tokens::SpaceLg * 2, std::ceil(text_size.y) + tokens::SpaceMd * 2);
    const ImVec2 start = ImGui::GetCursorScreenPos(), at(std::floor(start.x + room - box.x), start.y);
    ImGui::PushID(id);
    ImGui::SetCursorScreenPos(ImVec2(at.x - tokens::SpaceXs - kCopyButtonSize, at.y + box.y - kCopyButtonSize));
    CopyButton("##copy", text);
    ImGui::PopID();
    ImGui::SetCursorScreenPos(at);
    ImGui::Dummy(box);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(at, ImVec2(at.x + box.x, at.y + box.y), ToImU32(tokens::BgHover), tokens::RadiusGroup);
    dl->AddText(font, size, ImVec2(at.x + tokens::SpaceLg, at.y + tokens::SpaceMd), ToImU32(tokens::TextPrimary), text.data(), text.data() + text.size(), wrap);
}

bool ChangeRow(const char* id, const ChangeRowProps& props) {
    const float button_w = props.action ? ButtonWidth(props.action, ButtonSize::Sm) + tokens::SpaceSm : 0;
    const ImVec2 chip = ChipSize(props.status);
    const float w = ImGui::GetContentRegionAvail().x, line = MeasureText(TextVariant::Body, "Ag").y, h = std::max(chip.y, line) + tokens::SpaceMd * 2;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(at, ImVec2(at.x + w, at.y + h), ToImU32(tokens::BgInset), tokens::RadiusSm);
    dl->AddRect(at, ImVec2(at.x + w, at.y + h), ToImU32(tokens::Border), tokens::RadiusSm);
    const auto center = [&](float height) { return std::floor(at.y + (h - height) * 0.5f); };
    ImGui::PushID(id);
    ImGui::SetCursorScreenPos(ImVec2(at.x + tokens::SpaceMd, center(chip.y)));
    Chip(props.status, props.tone);
    const float text_x = at.x + tokens::SpaceMd + chip.x + tokens::SpaceMd;
    ImGui::SetCursorScreenPos(ImVec2(text_x, center(line)));
    ShortText(TextVariant::Body, TextTone::Primary, props.text, std::max(20.0f, at.x + w - tokens::SpaceSm - button_w - text_x));
    bool clicked = false;
    if (props.action) {
        const float button_h = MeasureText(TextVariant::Control, "A").y + 6;
        ImGui::SetCursorScreenPos(ImVec2(at.x + w - button_w, center(button_h)));
        clicked = Button(props.action, {.size = ButtonSize::Sm, .disabled = props.disabled != nullptr, .tooltip = props.disabled});
    }
    ImGui::SetCursorScreenPos(at);
    ImGui::Dummy(ImVec2(w, h));
    ImGui::PopID();
    return clicked;
}

bool PromptButton(const char* id, std::string_view icon, std::string_view hint, float width) {
    const float h = MeasureText(TextVariant::Body, "Ag").y + tokens::SpaceSm * 2;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(std::max(1.0f, width), h));
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 end(at.x + width, at.y + h);
    dl->AddRectFilled(at, end, ToImU32(tokens::BgVoid), tokens::RadiusSm);
    dl->AddRect(at, end, ToImU32(hovered ? tokens::Accent : tokens::Border), tokens::RadiusSm);
    DrawIcon(dl, icon, ImVec2(at.x + tokens::SpaceMd + 8, at.y + h * 0.5f), 16, tokens::AccentHover);
    dl->PushClipRect(at, end, true);
    DrawTextShadowed(dl, TextVariant::Body, ImVec2(at.x + tokens::SpaceMd + 24, at.y + tokens::SpaceSm), hovered ? tokens::TextPrimary : tokens::TextSecondary, hint, false);
    dl->PopClipRect();
    return clicked;
}

}  // namespace boron::studio::ui
