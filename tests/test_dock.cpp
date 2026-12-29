#include "studio/dock/panel_dock.h"
#include "studio/serializer.h"
#include "studio/workspace.h"
#include "tests/config_folder.h"
#include "tests/ui_test_harness.h"

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <string>

using namespace boron;
using namespace boron::studio;
namespace tokens = studio::ui::tokens;

namespace {

struct TempFolder {
    std::filesystem::path path = std::filesystem::temp_directory_path() / ("boron_dock_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    TempFolder() { std::filesystem::create_directories(path); }
    ~TempFolder() { std::error_code ec; std::filesystem::remove_all(path, ec); }
};

// Two panels as a test needs them: "list" only on screen 0 and always at the bottom, "chat" everywhere and movable.
struct Window {
    AppConfigManager config;
    PanelDock dock{config};
    int screen = 0;
    ImVec2 view, list, chat;  // the sizes they were drawn with, 0 = not in this frame
    bool line = false;

    Window() {
        dock.Add({.id = "list", .title = "List", .here = [this] { return screen == 0; }, .render = [this] { list = ImGui::GetWindowSize(); }, .has_keys = [] { return true; }});
        dock.Add({.id = "chat", .title = "Chat", .at_first = {DockPlace::Bottom, false}, .moves = true, .render = [this] { chat = ImGui::GetWindowSize(); }, .line = [this] { line = true; }});
    }
    void Draw() {
        view = list = chat = {};
        line = false;
        dock.Around(ImGui::GetContentRegionAvail(), screen, [&] {
            dock.Below(ImGui::GetContentRegionAvail(), tokens::BgVoid, [&] { view = ImGui::GetWindowSize(); });
        });
    }
};

}  // namespace

TEST_CASE("Panels of the dock share the bottom as tabs, and move to the side or over the screen") {
    const TempFolder t;
    const tests::ConfigFolder settings(t.path);
    tests::HeadlessUiHarness ui(ImVec2(1440, 880));
    Window w;
    const auto draw = [&] { w.Draw(); };
    const auto frames = [&] { ui.RunFrame(draw); ui.RunFrame(draw); };
    frames();
    CHECK(w.dock.Showing("list"));
    CHECK(w.line);
    CHECK(w.list.y == doctest::Approx(tokens::ContentBrowserHeight - tokens::DockTabBarHeight));
    const float whole = w.view.y;

    w.dock.Show("chat");  // in front, in the same place
    frames();
    CHECK(w.dock.Showing("chat"));
    CHECK_FALSE(w.dock.Showing("list"));
    CHECK_FALSE(w.dock.HasKeys());  // the list is behind it
    CHECK(w.list.x == 0);
    CHECK(w.view.y == whole + tokens::DockLineHeight);
    CHECK_FALSE(w.line);

    w.screen = 1;  // a screen without the list
    frames();
    CHECK(w.dock.Showing("chat"));
    w.dock.Hide("chat");
    frames();
    CHECK(w.chat.x == 0);
    CHECK(w.line);
    CHECK(w.view.y > whole);
    w.screen = 0;
    frames();
    CHECK(w.dock.Showing("list"));
    CHECK(w.dock.HasKeys());

    w.dock.Move("chat", DockPlace::Side);
    frames();
    CHECK(w.dock.Showing("chat"));
    CHECK(w.dock.Showing("list"));
    CHECK(w.chat.x == tokens::SidePanelWidth);
    CHECK_FALSE(w.dock.CoversRight());

    w.dock.Move("chat", DockPlace::Full);
    frames();
    CHECK(w.dock.IsFull());
    CHECK(w.view.x == 0);
    CHECK(w.chat.x > 1300);
    CHECK_FALSE(w.dock.Showing("list"));
    w.screen = 1;  // going to another screen shows it, with the chat back beside it
    frames();
    CHECK_FALSE(w.dock.IsFull());
    CHECK(w.dock.At("chat") == PanelPlace{DockPlace::Side, true});
    CHECK(w.view.x > 0);

    w.dock.Move("list", DockPlace::Side);  // may not
    CHECK(w.dock.At("list").place == DockPlace::Bottom);
    w.dock.Show("nothing");
    CHECK_FALSE(w.dock.Showing("nothing"));
}

TEST_CASE("The dock is remembered, but a project never opens behind a panel") {
    const TempFolder t;
    const tests::ConfigFolder settings(t.path);
    {
        Window w;
        w.dock.Move("chat", DockPlace::Side);
        w.dock.Hide("list");
        w.config.SetSidePanelWidth(500);
    }
    {
        Window fresh;
        REQUIRE(fresh.config.Load());
        CHECK(fresh.config.SidePanelWidth() == 500);
        PanelDock dock(fresh.config);
        dock.Add({.id = "chat", .moves = true, .render = [] {}});
        dock.Add({.id = "list", .render = [] {}});
        CHECK(dock.At("chat") == PanelPlace{DockPlace::Side, true});
        CHECK_FALSE(dock.At("list").open);
        dock.Move("chat", DockPlace::Full);
        PanelDock later(fresh.config);
        later.Add({.id = "chat", .moves = true, .render = [] {}});
        CHECK_FALSE(later.At("chat").open);
        CHECK_FALSE(later.IsFull());
    }
}

TEST_CASE("In a small window the panel at the side leaves room for the screen") {
    const TempFolder t;
    const tests::ConfigFolder settings(t.path);
    tests::HeadlessUiHarness ui(ImVec2(tokens::MinStudioWindowWidth, tokens::MinStudioWindowHeight));
    AppConfigManager config;
    core::ProjectData p;
    std::string err;
    REQUIRE(CreateNewProjectOnDisk(t.path / "p", "Test", core::ProjectTemplateKind::RocketLanding, 2, p, err));
    StudioWorkspace ws(p, config, core::GetBuildInfo());
    const auto draw = [&] { ws.Render(nullptr, "headless"); };
    const auto width = [](std::string_view name) {
        for (const ImGuiWindow* w : ImGui::GetCurrentContext()->Windows) if (w->Active && std::string_view(w->Name).find(name) != std::string_view::npos) return w->Size.x;
        return 0.0f;
    };
    const auto frames = [&] { for (int i = 0; i < 3; ++i) ui.RunRootFrame(draw); };
    frames();
    CHECK(width("##right") > 0);
    ws.Panels().Move(kChatPanel, DockPlace::Side);
    for (const auto mode : {ui::StudioMode::Edit, ui::StudioMode::Preview, ui::StudioMode::Train}) {
        ws.State().mode = mode;
        frames();
        CHECK(ws.Panels().CoversRight());
        CHECK(width("##dock_side") >= tokens::SidePanelMinWidth);
        CHECK(width("##view") >= 400);
    }
    ws.State().mode = ui::StudioMode::Edit;
    ws.Panels().Hide(kChatPanel);
    frames();
    CHECK(width("##dock_side") == 0);
    CHECK_FALSE(ws.Panels().CoversRight());
}
