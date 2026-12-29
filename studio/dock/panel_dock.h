#pragma once

#include "studio/app_config.h"
#include "studio/dock/panel_place.h"
#include "studio/ui/components.h"

#include <array>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace boron::studio {

// A panel that the dock can show. It only draws what is inside it, and knows nothing about other panels or about where
// it stands. To add one, write a function that returns its DockPanel and Add() it in workspace.cpp.
struct DockPanel {
    std::string_view id;                    // in the settings, never change it
    const char* title = "";                 // on its tab
    PanelPlace at_first = {};               // until the user changes it
    bool moves = false;                     // the user can move it to the side, or make it full
    std::function<bool()> here = {};        // whether the screen that is shown has it. Empty = every screen
    std::function<void()> render;           // fills the window it is called in
    std::function<void(const ui::BarArea&)> tools = {};  // its own buttons, in the bar with the tabs
    std::function<void()> line = {};        // what is left of it at the bottom while it is closed. Empty = nothing
    std::function<bool()> has_keys = {};    // it was clicked last, so keys such as Delete are not for the scene
};

// Shows the panels around the screens: their tabs, places and sizes. Panels in the same place share it as tabs.
class PanelDock {
public:
    explicit PanelDock(AppConfigManager& config);

    void Add(DockPanel panel);

    // Everything between the menu bar and the status bar. `screen` draws what is not a panel of the dock, in a window of
    // its own. `screen_id` says which one that is: going to another one ends Full.
    void Around(ImVec2 area, int screen_id, const std::function<void()>& screen);
    // For the middle of a screen: `view` in a window of its own, and the panels at the bottom below it.
    void Below(ImVec2 area, const ImVec4& fill, const std::function<void()>& view);

    void Show(std::string_view id);         // opens it, in front of the other tabs
    void Hide(std::string_view id);
    void Move(std::string_view id, DockPlace place);
    PanelPlace At(std::string_view id) const;
    bool Showing(std::string_view id) const;  // the user can see it now

    bool IsFull() const { return !In(DockPlace::Full).empty(); }
    // In a small window, the panel at the side stands where the screen has its own right panel.
    bool CoversRight() const noexcept { return covers_right_; }
    bool HasKeys() const;

private:
    struct Slot {
        DockPanel panel;
        PanelPlace now;
        DockPlace before_full = DockPlace::Bottom;
    };
    Slot* Find(std::string_view id);
    const Slot* Find(std::string_view id) const;
    std::vector<const Slot*> In(DockPlace place) const;  // open, and on this screen
    const Slot* Front(DockPlace place) const;            // the tab that is shown there
    void Change(Slot& slot, PanelPlace now);
    void Render(DockPlace place, ImVec2 size);

    AppConfigManager& config_;
    std::vector<Slot> slots_;
    std::array<std::string, 3> front_;  // by place
    float bottom_height_, side_width_;
    bool covers_right_ = false;
    int screen_id_ = -1;
};

}  // namespace boron::studio
