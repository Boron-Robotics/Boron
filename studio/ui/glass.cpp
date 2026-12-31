#include "studio/ui/glass.h"

#include "studio/ui/tokens.h"
#include "studio/ui/typography.h"

#include <cmath>

namespace boron::studio::ui {

void GlassPanel(const char* id, const Backdrop& behind, const std::function<void()>& content) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(tokens::SpaceXs, tokens::SpaceXs));
    ImGui::BeginChild(id, ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeX | ImGuiChildFlags_AutoResizeY);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 lo = ImGui::GetWindowPos(), size = ImGui::GetWindowSize(), hi(lo.x + size.x, lo.y + size.y);
    const bool blurs = behind.blurred && behind.size.x > 0 && behind.size.y > 0;
    if (blurs) {
        const auto uv = [&](ImVec2 at) { return ImVec2((at.x - behind.at.x) / behind.size.x, (at.y - behind.at.y) / behind.size.y); };
        dl->AddImageRounded(behind.blurred, lo, hi, uv(lo), uv(hi), IM_COL32_WHITE, tokens::RadiusGlass);
    }
    dl->AddRectFilled(lo, hi, ImGui::GetColorU32(blurs ? tokens::GlassTint : tokens::FloatOverlayBg), tokens::RadiusGlass);
    dl->AddRect(lo, hi, ImGui::GetColorU32(tokens::GlassBorder), tokens::RadiusGlass);
    content();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

bool GlassChoice(const char* label, bool chosen) {
    const ImVec2 text = MeasureText(TextVariant::Control, label);
    const bool clicked = ImGui::InvisibleButton(label, ImVec2(std::ceil(text.x) + 2 * tokens::SpaceMd, tokens::ToolBtnHeight - 2 * tokens::SpaceXs));
    const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (chosen) dl->AddRectFilled(lo, hi, ImGui::GetColorU32(tokens::Accent), tokens::RadiusGroup);
    else if (ImGui::IsItemHovered()) dl->AddRectFilled(lo, hi, ImGui::GetColorU32(tokens::GlassHover), tokens::RadiusGroup);
    DrawTextShadowed(dl, TextVariant::Control, ImVec2(std::floor((lo.x + hi.x - text.x) * 0.5f), std::floor((lo.y + hi.y - text.y) * 0.5f)),
                     chosen ? tokens::TextOnColor : tokens::TextPrimary, label, false);
    return clicked;
}

void GlassLine() {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetWindowWidth() - 2 * tokens::SpaceXs;
    ImGui::Dummy(ImVec2(1, 7));
    ImGui::GetWindowDrawList()->AddLine(ImVec2(at.x + 6, at.y + 3), ImVec2(at.x + width - 6, at.y + 3), ImGui::GetColorU32(tokens::GlassBorder));
}

}  // namespace boron::studio::ui
