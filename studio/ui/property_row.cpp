#include "studio/ui/property_row.h"

#include "studio/ui/components.h"
#include "studio/ui/icons.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace boron::studio::ui {

namespace {

constexpr float kSpace = 6.0f;  // at least, between a name and its control

const RowHelp* g_row_help = nullptr;  // set while WithRowHelp draws its rows
std::string g_row_help_clicked;

// Room for the question mark behind a label, or 0 when the row has none.
float HelpMarkWidth(std::string_view label) {
    return g_row_help && g_row_help->has(label) ? 22.0f : 0.0f;
}

// The question mark behind a label, as tall as the row so that it is easy to hit.
void HelpMark(std::string_view label, ImVec2 pos, float height) {
    const float w = HelpMarkWidth(label);
    if (w == 0) return;
    ImGui::PushID(label.data(), label.data() + label.size());
    ImGui::SetCursorScreenPos(pos);
    if (ImGui::InvisibleButton("##help", ImVec2(w, height))) g_row_help_clicked = label;
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    DrawIcon(ImGui::GetWindowDrawList(), "help-circle", ImVec2(pos.x + 13, std::floor(pos.y + height * 0.5f)), 15,
             hovered || g_row_help->lit == label ? tokens::AccentHover : tokens::TextDisabled);
    ImGui::PopID();
}

}  // namespace

float SliderColumn() { return g_row_help ? 104.0f : 84.0f; }

float PropertyRow(std::string_view label, const RowNeeds& needs) {
    const ImVec2 row = ImGui::GetCursorScreenPos();
    const float row_x = ImGui::GetCursorPosX(), total = ImGui::GetContentRegionAvail().x, mark = HelpMarkWidth(label);
    const float start = needs.column > 0 ? needs.column : std::max(0.0f, total - needs.width);
    const ImVec2 size = MeasureText(TextVariant::Label, label);
    const bool beside = !needs.below || size.x + mark + kSpace <= start;
    const float most = std::max(1.0f, (beside ? start - kSpace : total) - mark);

    const bool centered = beside && needs.height > 0;
    if (centered) ImGui::SetCursorScreenPos(ImVec2(row.x, std::floor(row.y + (needs.height - size.y) * 0.5f)));
    ShortText(TextVariant::Label, TextTone::Secondary, label, most);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    if (mark > 0) {
        ImGui::SameLine(0, 0);
        HelpMark(label, centered ? ImVec2(b.x, row.y) : ImVec2(b.x, a.y + 1), centered ? needs.height : b.y - a.y);
    }
    if (centered) {
        ImGui::SetCursorScreenPos(ImVec2(row.x + start, row.y));
    } else if (beside) {
        ImGui::SameLine(row_x + start);
    } else if (needs.column <= 0) {
        ImGui::SetCursorPosX(row_x + start);
    }
    return beside ? total - start : total;
}

void LabelAbove(std::string_view label) {
    const float mark = HelpMarkWidth(label);
    ShortText(TextVariant::Label, TextTone::Secondary, label, std::max(1.0f, ImGui::GetContentRegionAvail().x - mark));
    if (mark == 0) return;
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), next = ImGui::GetCursorScreenPos();
    ImGui::SameLine(0, 0);
    HelpMark(label, ImVec2(b.x, a.y), b.y - a.y);
    ImGui::SetCursorScreenPos(next);
}

std::string WithRowHelp(const RowHelp& help, const std::function<void()>& rows) {
    g_row_help = &help;
    g_row_help_clicked.clear();
    rows();
    g_row_help = nullptr;
    return std::exchange(g_row_help_clicked, {});
}

}  // namespace boron::studio::ui
