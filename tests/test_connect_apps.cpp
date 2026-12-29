#include "core/text.h"
#include "local_link/caller.h"
#include "studio/agent/app_requests.h"
#include "studio/panels/connect_apps_panel.h"
#include "tests/chat_workspace.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <future>

using namespace boron;
using namespace boron::studio;
using State = AgentChanges::State;
using tests::ChatWorkspace;

namespace {

mcp::ToolReply Add(ChatWorkspace& w, const char* name) { return w.ws->RunForApp("Antigravity", {"scene.add", {{"kind", "Spawn Point"}, {"name", name}}}); }

}  // namespace

TEST_CASE("What an app changes is in the chat, one step each, and can be taken back") {
    ChatWorkspace w(false);
    auto& talk = w.ws->Chat().Talk();
    const auto& triggers = w.ws->State().project.triggers;
    const size_t before = triggers.size();
    const auto reply = Add(w, "Spawn_X");
    CHECK(reply.ok);
    CHECK(reply.text.find("Spawn_X") != std::string::npos);
    CHECK(triggers.size() == before + 1);
    CHECK(Add(w, "Spawn_Y").ok);
    REQUIRE(talk.Messages().size() == 2);
    CHECK(talk.Messages()[0].from == "Antigravity");
    CHECK(talk.Messages()[0].text.empty());
    CHECK(talk.Messages()[1].changes.texts.size() == 1);

    // Reading, and what does not work, leave nothing behind.
    CHECK(w.ws->RunForApp("Antigravity", {"scene.list", nlohmann::json::object()}).ok);
    const auto wrong = w.ws->RunForApp("Antigravity", {"scene.read", {{"item", "Nobody"}}});
    CHECK_FALSE(wrong.ok);
    CHECK(wrong.text.find("Nobody") != std::string::npos);
    CHECK_FALSE(w.ws->RunForApp("Antigravity", {"no.such", nlohmann::json::object()}).ok);
    CHECK(talk.Messages().size() == 2);

    // Only the last can be taken back at first, and then the one before it.
    w.Press(ImGuiKey_L, ImGuiMod_Ctrl);
    w.Frames(3);
    CHECK_FALSE(talk.Messages()[0].changes.can_set);
    CHECK(talk.Messages()[1].changes.can_set);
    talk.Toggle(talk.Messages()[1]);
    w.Frames(1);
    CHECK(triggers.size() == before + 1);
    CHECK(talk.Messages()[1].changes.state == State::Undone);
    CHECK(talk.Messages()[0].changes.can_set);
    w.ws->State().Undo();  // the same as the button
    w.Frames(1);
    CHECK(triggers.size() == before);
    CHECK(talk.Messages()[0].changes.state == State::Undone);
}

TEST_CASE("What is locked stays as it is, and an app learns what is selected") {
    ChatWorkspace w(false);
    auto& ed = w.ws->State();
    const std::string id = ed.project.obstacles.front().id;
    ed.locked = {id};
    ed.selected = id;
    CHECK(w.ws->RunForApp("App", {"scene.selected", nlohmann::json::object()}).text.find("`" + id + "`") != std::string::npos);
    const auto reply = w.ws->RunForApp("App", {"scene.remove", {{"item", id}}});
    CHECK_FALSE(reply.ok);
    CHECK(reply.text.find("locked") != std::string::npos);
    CHECK(ed.project.obstacles.front().id == id);
}

TEST_CASE("While a training runs an app can look but not change") {
    ChatWorkspace w(false);
    std::optional<core::Training> training;
    Editor editor(w.ws->State().project);
    EditorAccess access(editor, [&]() -> const std::optional<core::Training>& { return training; }, [] { return std::vector<core::CheckNote>(); });
    ChangeBook book(access);
    Conversation talk(nullptr);
    const agent::ToolCall add{"scene.add", {{"kind", "Goal Zone"}}}, list{"scene.list", nlohmann::json::object()};
    training.emplace().status.state = core::TrainingState::Running;
    REQUIRE(access.IsTraining());
    CHECK(RunForApp("App", list, access, book, talk).ok);
    const auto reply = RunForApp("App", add, access, book, talk);
    CHECK_FALSE(reply.ok);
    CHECK(reply.text == core::Word("mcp.training"));
    CHECK(talk.Messages().empty());
    training.reset();
    CHECK(RunForApp("App", add, access, book, talk).ok);
    CHECK(talk.Messages().size() == 1);
}

TEST_CASE("Apps are only let in after the user said so, and that is remembered") {
    ChatWorkspace w(false);
    CHECK_FALSE(w.config.AppsAllowed());
    local_link::Caller app(mcp::MeetingPlace(), "Claude");
    CHECK(app.Connect() == local_link::Caller::State::NobodyThere);
    w.ws->ConnectApps().Open();
    w.Frames(3);
    CHECK(w.ws->ConnectApps().IsOpen());
    REQUIRE(w.config.AllowApps(true));
    CHECK(app.Connect() == local_link::Caller::State::Fine);
    CHECK(tests::Until([&] { return w.config.Apps().Apps() == std::vector<std::string>{"Claude"}; }));
    w.Frames(3);  // with its name
    {
        AppConfigManager again;
        CHECK_FALSE(again.AppsAllowed());
        again.Load();
        CHECK(again.AppsAllowed());
    }
    CHECK(w.config.AllowApps(false));
    CHECK(app.Connect() == local_link::Caller::State::NobodyThere);
    AppConfigManager later;
    later.Load();
    CHECK_FALSE(later.AppsAllowed());
    w.Press(ImGuiKey_Escape);
    w.Frames(2);
    CHECK_FALSE(w.ws->ConnectApps().IsOpen());
}

TEST_CASE("What is copied into other apps is right for any folder") {
    const std::string program = R"(C:\My "Apps"\Boron\boron_mcp.exe)";
    const auto settings = nlohmann::json::parse(SettingsForApps(program));
    CHECK(settings["mcpServers"]["boron"]["command"] == program);
    CHECK(CommandForClaudeCode("/Applications/My Apps/boron_mcp") == "claude mcp add --scope user boron -- \"/Applications/My Apps/boron_mcp\"");
}
