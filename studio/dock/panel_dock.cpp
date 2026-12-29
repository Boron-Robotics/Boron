#include "studio/dock/panel_dock.h"

#include "core/text.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace boron::studio {

using namespace ui;
using core::Word;

namespace {

constexpr float kMinViewHeight = 160.0f;
constexpr float kMinCenterWidth = 480.0f;
constexpr ImGuiWindowFlags kStill = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

// A part of the window without padding or scrolling.
void Area(const char* id, ImVec2 size, const ImVec4& fill, const std::function<void()>& body) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, fill);
    ImGui::BeginChild(id, size, ImGuiChildFlags_None, kStill);
    ImGui::PopStyleColor();
    body();
    ImGui::EndChild();
}

}  // namespace

PanelDock::PanelDock(AppConfigManager& config) : config_(config), bottom_height_(config.ContentBrowserHeight()), side_width_(config.SidePanelWidth()) {}

void PanelDock::Add(DockPanel panel) {
    PanelPlace now = config_.PanelAt(panel.id).value_or(panel.at_first);
    if (!panel.moves) now.place = panel.at_first.place;
    // A project never opens behind a panel.
    const DockPlace before = now.place == DockPlace::Full ? DockPlace::Bottom : now.place;
    if (now.place == DockPlace::Full) now = {before, false};
    slots_.push_back({std::move(panel), now, before});
}

PanelDock::Slot* PanelDock::Find(std::string_view id) {
    const auto it = std::find_if(slots_.begin(), slots_.end(), [&](const Slot& s) { return s.panel.id == id; });
    return it == slots_.end() ? nullptr : &*it;
}

const PanelDock::Slot* PanelDock::Find(std::string_view id) const { return const_cast<PanelDock*>(this)->Find(id); }

std::vector<const PanelDock::Slot*> PanelDock::In(DockPlace place) const {
    std::vector<const Slot*> out;
    for (const auto& s : slots_) if (s.now.open && s.now.place == place && (!s.panel.here || s.panel.here())) out.push_back(&s);
    return out;
}

const PanelDock::Slot* PanelDock::Front(DockPlace place) const {
    const auto all = In(place);
    for (const Slot* s : all) if (s->panel.id == front_[static_cast<size_t>(place)]) return s;
    return all.empty() ? nullptr : all.front();
}

void PanelDock::Change(Slot& slot, PanelPlace now) {
    if (now.place == DockPlace::Full && slot.now.place != DockPlace::Full) slot.before_full = slot.now.place;
    slot.now = now;
    if (now.open) front_[static_cast<size_t>(now.place)] = slot.panel.id;
    config_.SetPanelAt(slot.panel.id, now);
}

void PanelDock::Show(std::string_view id) {
    if (Slot* s = Find(id)) Change(*s, {s->now.place, true});
}

void PanelDock::Hide(std::string_view id) {
    Slot* s = Find(id);
    if (!s) return;
    // It opens again next to the screen, not in front of it.
    Change(*s, {s->now.place == DockPlace::Full ? s->before_full : s->now.place, false});
}

void PanelDock::Move(std::string_view id, DockPlace place) {
    if (Slot* s = Find(id); s && s->panel.moves) Change(*s, {place, true});
}

PanelPlace PanelDock::At(std::string_view id) const {
    const Slot* s = Find(id);
    return s ? s->now : PanelPlace{DockPlace::Bottom, false};
}

bool PanelDock::Showing(std::string_view id) const {
    const Slot* s = Find(id);
    return s && Front(s->now.place) == s && (s->now.place == DockPlace::Full || !IsFull());
}

bool PanelDock::HasKeys() const {
    return std::any_of(slots_.begin(), slots_.end(), [&](const Slot& s) { return s.panel.has_keys && Showing(s.panel.id) && s.panel.has_keys(); });
}

void PanelDock::Around(ImVec2 area, int screen_id, const std::function<void()>& screen) {
    if (std::exchange(screen_id_, screen_id) != screen_id) {
        for (auto& s : slots_) if (s.now.open && s.now.place == DockPlace::Full) Change(s, {s.before_full, true});
    }
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    covers_right_ = false;
    if (IsFull()) {
        Render(DockPlace::Full, area);
    } else if (!Front(DockPlace::Side)) {
        Area("##screen", area, tokens::BgVoid, screen);
    } else {
        // The chosen width is kept as is; only what is shown shrinks when the window is narrow.
        const float room = area.x - tokens::SplitterHeight, needed = tokens::HierarchyMinWidth + kMinCenterWidth;
        const float widest = std::max(tokens::SidePanelMinWidth, std::min(area.x * 0.5f, room - needed));
        const float width = std::floor(std::clamp(side_width_, tokens::SidePanelMinWidth, widest));
        covers_right_ = room - width < needed + tokens::InspectorWidth;
        Area("##screen", ImVec2(room - width, area.y), tokens::BgVoid, screen);
        ImGui::SameLine(0, 0);
        float dragged = width;
        const SplitterEvent event = VerticalSplitter("##side_split", area.y, &dragged, tokens::SidePanelMinWidth, widest, tokens::SidePanelWidth, PanelSide::Right);
        if (event != SplitterEvent::None) side_width_ = dragged;
        if (event == SplitterEvent::Done) config_.SetSidePanelWidth(side_width_);
        ImGui::SameLine(0, 0);
        Render(DockPlace::Side, ImVec2(width, area.y));
    }
    ImGui::PopStyleVar();
}

void PanelDock::Below(ImVec2 area, const ImVec4& fill, const std::function<void()>& view) {
    std::vector<const Slot*> lines;
    for (const auto& s : slots_) if (!s.now.open && s.panel.line && (!s.panel.here || s.panel.here())) lines.push_back(&s);
    const float lines_h = tokens::DockLineHeight * static_cast<float>(lines.size());
    const bool open = Front(DockPlace::Bottom) != nullptr;
    // As with the width, the chosen height is kept.
    const float tallest = std::max(tokens::ContentBrowserMinHeight, area.y - lines_h - kMinViewHeight);
    const float height = open ? std::floor(std::clamp(bottom_height_, tokens::ContentBrowserMinHeight, tallest)) : 0;

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::BeginGroup();
    Area("##view", ImVec2(area.x, area.y - lines_h - (open ? height + tokens::SplitterHeight : 0)), fill, view);
    if (open) {
        float dragged = height;
        const SplitterEvent event = HorizontalSplitter("##bottom_split", area.x, &dragged, tokens::ContentBrowserMinHeight, tallest, tokens::ContentBrowserHeight);
        if (event != SplitterEvent::None) bottom_height_ = dragged;
        if (event == SplitterEvent::Done) config_.SetContentBrowserHeight(bottom_height_);
        Render(DockPlace::Bottom, ImVec2(area.x, height));
    }
    for (const Slot* s : lines) {
        ImGui::PushID(s->panel.id.data());
        Area("##line", ImVec2(area.x, tokens::DockLineHeight), tokens::BgPanel, s->panel.line);
        ImGui::PopID();
    }
    ImGui::EndGroup();
    ImGui::PopStyleVar();
}

void PanelDock::Render(DockPlace place, ImVec2 size) {
    static constexpr const char* kIds[] = {"##dock_bottom", "##dock_side", "##dock_full"};
    Area(kIds[static_cast<size_t>(place)], size, tokens::BgPanel, [&] {
        const auto all = In(place);
        const Slot* front = Front(place);
        std::vector<std::string_view> titles;
        for (const Slot* s : all) titles.push_back(s->panel.title);
        int tab = static_cast<int>(std::find(all.begin(), all.end(), front) - all.begin());
        const ImVec2 top = ImGui::GetCursorScreenPos();
        float x = 0;
        if (DockTabs("##tabs", titles, &tab, &x)) {
            front = all[static_cast<size_t>(tab)];
            front_[static_cast<size_t>(place)] = front->panel.id;
        }
        const ImVec2 below = ImGui::GetCursorScreenPos();
        BarArea bar{.min = ImVec2(x + tokens::SpaceMd, top.y), .width = top.x + size.x - tokens::SpaceMd - x - tokens::SpaceMd, .height = tokens::DockTabBarHeight};

        // What the user asks for here happens after the panel is drawn.
        std::optional<DockPlace> to;
        bool hide = false;
        if (front->panel.moves) {
            const std::array<std::string_view, 3> places = {Word("dock.bottom"), Word("dock.side"), Word("dock.full")};
            float pills = tokens::SpaceSm + ButtonWidth(Word("dock.hide"), ButtonSize::Sm) + 6;
            for (const auto& name : places) pills += MeasureText(TextVariant::Control, name).x + 20;
            bar.width = std::max(0.0f, bar.width - pills);
            ImGui::SetCursorScreenPos(ImVec2(bar.Right(), bar.CenterY(MeasureText(TextVariant::Control, places[0]).y + 10)));
            ControlRow("##place", {
                [&] {
                    int now = static_cast<int>(place);
                    if (FilterPills("##places", places, &now)) to = static_cast<DockPlace>(now);
                },
                [&] { hide = Button(Word("dock.hide"), {.size = ButtonSize::Sm}); },
            });
        }
        if (front->panel.tools) front->panel.tools(bar);
        ImGui::SetCursorScreenPos(below);
        // By its own name, so that a panel keeps its place in a list while other tabs are looked at.
        Area(std::string(front->panel.id).c_str(), ImVec2(0, 0), tokens::BgPanel, front->panel.render);
        const std::string id(front->panel.id);
        if (hide) Hide(id);
        else if (to) Move(id, *to);
    });
}

}  // namespace boron::studio
