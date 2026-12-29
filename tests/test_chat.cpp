#include "core/text.h"
#include "studio/agent/agent_view.h"
#include "studio/agent/sample_agent.h"
#include "studio/agent/tool_agent.h"
#include "studio/panels/chat_panel.h"
#include "studio/serializer.h"
#include "studio/ui/prompt_field.h"
#include "studio/workspace.h"
#include "tests/config_folder.h"
#include "tests/ui_test_harness.h"

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <string>

using namespace boron;
using namespace boron::studio;
using studio::ui::MendPrompt;
using studio::ui::PlainPrompt;
using studio::ui::WrappedPrompt;
using studio::ui::WrapPrompt;

namespace {

struct Workspace {
    std::filesystem::path dir = std::filesystem::temp_directory_path() / ("boron_chat_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    tests::ConfigFolder settings{dir / "config"};
    tests::HeadlessUiHarness ui{ImVec2(1440, 880)};
    AppConfigManager config;
    std::unique_ptr<StudioWorkspace> ws;

    Workspace() {
        ImGui::GetIO().ConfigMacOSXBehaviors = false;  // the same keys on every system
        core::ProjectData p;
        std::string err;
        REQUIRE(CreateNewProjectOnDisk(dir / "p", "Test", core::ProjectTemplateKind::RocketLanding, 2, p, err));
        ws = std::make_unique<StudioWorkspace>(std::move(p), config, core::GetBuildInfo());
        Frames(2);
    }
    ~Workspace() { std::error_code ec; std::filesystem::remove_all(dir, ec); }
    void Frames(int n) { while (n-- > 0) ui.RunRootFrame([&] { ws->Render(nullptr, "headless"); }); }
    void Press(ImGuiKey key, ImGuiKey mod = ImGuiKey_None) {
        auto& io = ImGui::GetIO();
        if (mod) io.AddKeyEvent(mod, true);
        io.AddKeyEvent(key, true);
        Frames(1);
        io.AddKeyEvent(key, false);
        if (mod) io.AddKeyEvent(mod, false);
        Frames(1);
    }
    void Type(const char* text) { ImGui::GetIO().AddInputCharactersUTF8(text); Frames(2); }
};

// Every character is 1 wide.
WrappedPrompt Wrap(std::string_view text, size_t caret, float width) {
    return WrapPrompt(text, caret, width, [](std::string_view s) { return static_cast<float>(s.size()); });
}

}  // namespace

TEST_CASE("Long prompts are broken at words, and read back as they were typed") {
    CHECK(Wrap("one two three", 13, 8).text == "one two \r\nthree");
    CHECK(Wrap("one two three", 13, 8).caret == 15);
    CHECK(Wrap("one two three", 3, 8).caret == 3);
    CHECK(Wrap("a\nb", 3, 8).text == "a\nb");
    CHECK(Wrap("a\n", 2, 8) == WrappedPrompt{"a\n", 2});
    CHECK(Wrap("", 0, 8) == WrappedPrompt{"", 0});
    CHECK(Wrap("abcdefghij", 10, 4).text == "abcd\r\nefgh\r\nij");  // a word that is too long
    CHECK(Wrap("\xC3\xBC\xC3\xBC\xC3\xBC", 6, 3).text == "\xC3\xBC\r\n\xC3\xBC\r\n\xC3\xBC");  // never inside a letter
    CHECK(Wrap("word", 4, 0).text == "w\r\no\r\nr\r\nd");     // and always ends

    const std::string text = "Move the left wing to the other side,\nthen replace the motor with a piston \xC3\xBC";
    for (float width = 3; width < 90; width += 5) {
        const auto once = Wrap(text, 20, width);
        CHECK(PlainPrompt(once.text) == text);
        for (float other : {4.0f, 30.0f, 200.0f}) CHECK(Wrap(once.text, once.caret, other) == Wrap(text, 20, other));
    }
}

TEST_CASE("Deleting at a break that was made deletes the character beside it") {
    const WrappedPrompt before = {"one two \r\nthree", 10};  // the caret is before "three"
    const auto backspace = MendPrompt(before, "one two \rthree", 9);
    CHECK(PlainPrompt(backspace.text) == "one twothree");
    CHECK(backspace.caret == 7);
    const auto del = MendPrompt({before.text, 9}, "one two \rthree", 9);  // Delete at the end of the line
    CHECK(PlainPrompt(del.text) == "one two hree");
    CHECK(MendPrompt({"a\nb", 2}, "ab", 1).text == "ab");  // a break of the user
    CHECK(MendPrompt({"abc", 3}, "ab", 2).text == "ab");
    CHECK(MendPrompt({"abc", 3}, "abcd", 4).text == "abcd");
}

TEST_CASE("The conversation waits for its answer, and changes can be undone") {
    Conversation talk(std::make_unique<SampleAgent>());
    CHECK_FALSE(talk.Ask("  \n ", {}));
    CHECK(talk.Ask("  Is it good?\n", {.screen = AgentScreen::Train, .sees = {}}));
    CHECK(talk.Messages().front().text == "Is it good?");
    CHECK(talk.Thinking());
    CHECK_FALSE(talk.Ask("And this?", {}));
    talk.Update(SampleAgent::kThinks / 2);
    CHECK(talk.Thinking());
    talk.Update(SampleAgent::kThinks);
    REQUIRE(talk.Messages().size() == 2);
    CHECK_FALSE(talk.Thinking());
    auto& answer = talk.Messages().back();
    REQUIRE(answer.changes.texts.size() == 1);
    using State = AgentChanges::State;
    CHECK(answer.changes.state == State::Suggested);  // a training is only advised
    talk.Toggle(answer);
    CHECK(answer.changes.state == State::Applied);
    talk.Toggle(answer);
    CHECK(answer.changes.state == State::Suggested);

    CHECK(talk.Ask("Stop", {}));
    talk.Stop();
    talk.Update(100);
    CHECK(talk.Messages().size() == 3);
    talk.StartOver();
    CHECK(talk.Messages().empty());
}

TEST_CASE("A typed tool changes the project, and its answer takes that back while nothing else changed") {
    using State = AgentChanges::State;
    Workspace w;
    auto& talk = w.ws->Chat().Talk();
    auto& ed = w.ws->State();
    const auto ask = [&](const char* text) -> ChatMessage& {
        CHECK(talk.Ask(text, {}));
        w.Frames(2);
        return talk.Messages().back();
    };
    const size_t engines = ed.project.engines.size();
    const auto force = [&] { return ed.project.engines[0].max_force; };
    const float before = force();
    ask("/settings.set item=Main_Engine name=\"Max Force\" value=5");
    CHECK(force() == 5);
    CHECK(ed.Dirty());
    const auto message = [&](size_t i) -> ChatMessage& { return talk.Messages()[i]; };
    CHECK(message(1).changes.state == State::Done);
    CHECK(message(1).changes.can_set);
    talk.Toggle(message(1));
    w.Frames(1);
    CHECK(force() == before);
    CHECK(message(1).changes.state == State::Undone);
    talk.Toggle(message(1));
    w.Frames(1);
    CHECK(force() == 5);

    // The keys do the same, and the answer knows.
    ed.Undo();
    w.Frames(1);
    CHECK(message(1).changes.state == State::Undone);
    ed.Redo();
    w.Frames(1);
    CHECK(message(1).changes.state == State::Done);

    // Something else was done since: taking it back would take that along.
    ask("/scene.add kind=thruster on=Body");
    CHECK(ed.project.engines.size() == engines + 1);
    CHECK_FALSE(message(1).changes.can_set);
    CHECK(message(3).changes.can_set);
    talk.Toggle(message(1));
    CHECK(force() == 5);
    CHECK(talk.Messages().back().text == core::Word("ai.change.too_late"));
    ed.project.sim.wind_gust_amplitude = 3;  // the user
    ed.Changed();
    w.Frames(1);
    CHECK_FALSE(message(3).changes.can_set);
    ed.Undo();
    w.Frames(1);
    CHECK(message(3).changes.can_set);

    // What fails or only reads changes nothing.
    const uint64_t version = ed.Version();
    CHECK(ask("/scene.remove item=Nothing").changes.texts.empty());
    CHECK(ask("/scene.list").text.find("Main_Engine") != std::string::npos);
    CHECK(ask("/help").text.find("/scene.add") != std::string::npos);
    CHECK(ed.Version() == version);
    CHECK_FALSE(talk.Messages().back().text.empty());
    talk.StartOver();
    w.Frames(1);
}

TEST_CASE("While a training runs, changes are only suggested") {
    using State = AgentChanges::State;
    Workspace w;
    Editor ed(w.ws->State().project);
    std::optional<core::Training> training = core::Training{};
    EditorAccess access(ed, [&]() -> const std::optional<core::Training>& { return training; }, [] { return std::vector<core::CheckNote>(); });
    Conversation talk(std::make_unique<ToolAgent>(access, std::make_unique<SampleAgent>()));
    CHECK(talk.Ask("/settings.set item=project name=Alive value=1", {}));
    talk.Update(0);
    auto& answer = talk.Messages().back();
    CHECK(answer.changes.state == State::Suggested);
    CHECK(ed.project.rewards.alive == 0);
    // The user changes something else before applying it. Both stay.
    ed.project.rewards.pace = 0.5f;
    ed.Changed();
    talk.Update(0);
    CHECK(answer.changes.can_set);
    talk.Toggle(answer);
    talk.Update(0);
    CHECK(answer.changes.state == State::Applied);
    CHECK(ed.project.rewards.alive == 1);
    CHECK(ed.project.rewards.pace == 0.5f);
    talk.Toggle(answer);
    CHECK(ed.project.rewards.alive == 0);
    CHECK(ed.project.rewards.pace == 0.5f);
    talk.Update(0);
    CHECK(answer.changes.state == State::Suggested);
}

TEST_CASE("The chat opens with a key, sends with Enter and keeps its draft") {
    Workspace w;
    auto& chat = w.ws->Chat();
    auto& dock = w.ws->Panels();
    CHECK_FALSE(dock.Showing(kChatPanel));
    w.Press(ImGuiKey_L, ImGuiMod_Ctrl);
    w.Frames(2);
    REQUIRE(dock.Showing(kChatPanel));
    CHECK(chat.Prompt().Typing());

    w.Type("Hello");
    w.Press(ImGuiKey_Enter, ImGuiMod_Shift);
    w.Type("there");
    CHECK(chat.Prompt().Text() == "Hello\nthere");
    CHECK(chat.Talk().Messages().empty());
    w.Press(ImGuiKey_Escape);
    CHECK_FALSE(chat.Prompt().Typing());
    CHECK(chat.Prompt().Text() == "Hello\nthere");
    w.Press(ImGuiKey_L, ImGuiMod_Ctrl);  // closed and opened again
    CHECK_FALSE(dock.Showing(kChatPanel));
    w.Press(ImGuiKey_L, ImGuiMod_Ctrl);
    w.Frames(2);
    w.Press(ImGuiKey_Enter);
    REQUIRE(chat.Talk().Messages().size() == 1);
    CHECK(chat.Talk().Messages()[0].text == "Hello\nthere");
    CHECK(chat.Prompt().Text().empty());
    w.Frames(2);
    CHECK(chat.Prompt().Typing());  // ready for the next one
    w.Frames(90);
    CHECK(chat.Talk().Messages().size() == 2);

    // Longer than one line: broken on the screen, whole when it is sent.
    std::string story;
    for (int i = 0; i < 60; ++i) story += "word" + std::to_string(i) + " ";
    w.Type(story.c_str());
    CHECK(chat.Prompt().Text() == story);
    w.Press(ImGuiKey_Backspace);
    CHECK(chat.Prompt().Text() == story.substr(0, story.size() - 1));
    w.Press(ImGuiKey_Enter);
    CHECK(chat.Talk().Messages().at(2).text == story.substr(0, story.size() - 1));
}

TEST_CASE("Keys that are meant for the chat never change the scene") {
    Workspace w;
    auto& ed = w.ws->State();
    const std::string part = ed.project.parts.back().id;
    const size_t parts = ed.project.parts.size();
    ed.Select(part);
    w.Press(ImGuiKey_L, ImGuiMod_Ctrl);
    w.Frames(2);
    w.Press(ImGuiKey_Backspace);  // in the empty field
    w.Press(ImGuiKey_Escape);     // leaves the field, not the chat
    w.Press(ImGuiKey_Delete);
    CHECK(ed.project.parts.size() == parts);
    CHECK(ed.selected == part);
    w.ws->Panels().Move(kChatPanel, DockPlace::Full);
    w.Frames(2);
    w.Press(ImGuiKey_Escape);
    w.Press(ImGuiKey_Delete);
    CHECK(ed.project.parts.size() == parts);
    CHECK_FALSE(ed.Dirty());
}

TEST_CASE("The chat is on every screen, in every place, and knows what is open") {
    Workspace w;
    auto& ed = w.ws->State();
    auto& chat = w.ws->Chat();
    struct Screen { ui::StudioMode mode; WorkspaceView view; AgentScreen is; };
    for (const auto& s : {Screen{ui::StudioMode::Edit, WorkspaceView::Scene, AgentScreen::Scene}, Screen{ui::StudioMode::Edit, WorkspaceView::Blueprint, AgentScreen::Blueprint},
                          Screen{ui::StudioMode::Preview, WorkspaceView::Scene, AgentScreen::Preview}, Screen{ui::StudioMode::Train, WorkspaceView::Scene, AgentScreen::Train}}) {
        ed.mode = s.mode;
        ed.view = s.view;
        w.Frames(2);
        CHECK(ScreenOf(ed) == s.is);
        const auto view = LookAtScreen(ed, w.ws->Train().Current());
        CHECK(view.screen == s.is);
        CHECK_FALSE(view.sees.empty());
        chat.Talk().StartOver();
        for (const DockPlace place : {DockPlace::Bottom, DockPlace::Side, DockPlace::Full}) {
            w.ws->Panels().Move(kChatPanel, place);
            w.Frames(3);
            CHECK(w.ws->Panels().Showing(kChatPanel));
            CHECK(chat.Talk().Ask("Explain this", view));
            w.Frames(90);
            CHECK_FALSE(chat.Talk().Thinking());
        }
        CHECK(chat.Talk().Messages().size() == 6);
        w.ws->Panels().Hide(kChatPanel);
        CHECK(w.ws->Panels().At(kChatPanel).place == DockPlace::Side);  // where it was before it was full
    }
    ed.mode = ui::StudioMode::Edit;
    ed.view = WorkspaceView::Scene;
    ed.Select(ed.project.engines.front().id);
    CHECK(LookAtScreen(ed, {}).sees.back() == ed.project.engines.front().name);
}
