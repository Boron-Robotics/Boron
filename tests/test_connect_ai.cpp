#include "core/text.h"
#include "studio/agent/ai_connection.h"
#include "studio/panels/connect_ai_panel.h"
#include "studio/workspace.h"
#include "studio/serializer.h"
#include "tests/chat_workspace.h"

#include <doctest/doctest.h>

#include <fstream>
#include <set>
#include <sstream>

using namespace boron;
using namespace boron::studio;
using agent::AiError;
using tests::ChatWorkspace;
using tests::FakeAi;

namespace {

const agent::Provider& Of(const char* id) { return *agent::FindProvider(id); }

std::string ReadAll(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::stringstream out;
    out << in.rdbuf();
    return out.str();
}

}  // namespace

TEST_CASE("Every problem has its own sentence") {
    std::set<std::string> all;
    for (int e = 1; e <= static_cast<int>(AiError::Other); ++e) {
        const std::string text = ProblemText({static_cast<AiError>(e), "the reason"}, &Of("claude"));
        CAPTURE(text);
        CHECK(text.size() > 20);
        CHECK(text.find('{') == std::string::npos);
        CHECK(all.insert(text).second);
        CHECK_FALSE(ProblemText({static_cast<AiError>(e)}, nullptr).empty());
    }
    CHECK(ProblemText({}, nullptr).empty());
}

TEST_CASE("Without an AI the chat asks for one, keeps what was typed, and typed tools work") {
    ChatWorkspace w(false);
    auto& chat = w.ws->Chat();
    w.Press(ImGuiKey_L, ImGuiMod_Ctrl);
    w.Frames(2);
    w.Type("Make it lighter");
    w.Press(ImGuiKey_Enter);
    CHECK(w.ws->ConnectAi().IsOpen());
    CHECK(chat.Talk().Messages().empty());
    CHECK(chat.Prompt().Text() == "Make it lighter");
    w.Frames(3);
    w.Press(ImGuiKey_Escape);
    w.Frames(2);
    CHECK_FALSE(w.ws->ConnectAi().IsOpen());
    CHECK(chat.Talk().Ask("/scene.list", {}));
    w.Frames(2);
    CHECK(chat.Talk().Messages().back().text.find("Main_Engine") != std::string::npos);
    CHECK(w.ai.server.All().empty());
}

TEST_CASE("The window connects with a typed key, which ends up in no file") {
    ChatWorkspace w(false);
    auto& ai = w.config.Ai();
    w.ws->ConnectAi().Open(ai);
    w.Frames(3);
    for (const char* id : {"claude", "chatgpt", "gemini", "grok", "deepseek"}) {
        CAPTURE(id);
        CHECK(tests::ConnectTo(ai, Of(id)));
        w.Frames(3);  // with the models
        CHECK(ai.Current() == &Of(id));
    }
    ai.Connect(Of("grok"), "wrong");
    for (int i = 0; i < 200 && ai.Busy(); ++i) { w.Frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
    CHECK(ai.LastProblem().error == AiError::WrongKey);
    w.Frames(3);
    ai.Disconnect(Of("grok"));
    w.Frames(3);
    w.config.Save();
    w.ws->RememberView();
    for (const auto& file : std::filesystem::recursive_directory_iterator(w.dir)) {
        if (file.is_regular_file()) CHECK_MESSAGE(ReadAll(file.path()).find(FakeAi::kKey) == std::string::npos, file.path().string());
    }
}

TEST_CASE("The settings remember who answers with which model, and a damaged file only forgets that") {
    ChatWorkspace w(false);
    const auto file = w.config.ConfigFilePath();
    const auto write = [&](const char* ai) { std::ofstream(file) << R"({"train_views": 2, "ai": )" << ai << "}"; };
    w.config.Save();
    write(R"({"provider": "gemini", "connected": {"gemini": {"model": "gemini-x", "model_name": "Gemini X", "key_end": "WXYZ"}}})");
    {
        AppConfigManager later;
        CHECK(later.Load());
        REQUIRE(later.Ai().Current());
        CHECK(later.Ai().Current()->id == std::string("gemini"));
        CHECK(later.Ai().AccountOf(Of("gemini"))->model_name == "Gemini X");
        CHECK(later.Save());
        AppConfigManager again;
        CHECK(again.Load());
        CHECK(again.Ai().Known() == later.Ai().Known());
        // This key is only in memory, so it is not promised for the next time.
        REQUIRE(tests::ConnectTo(again.Ai(), Of("claude")));
    }
    {
        AppConfigManager later;
        CHECK(later.Load());
        CHECK_FALSE(later.Ai().AccountOf(Of("claude")));
        CHECK(later.Ai().Current()->id == std::string("gemini"));
    }
    for (const char* broken : {"3", R"({"provider": 5})", R"({"provider": "claude", "connected": {"claude": {}}})", R"({"provider": "claude", "connected": 7})"}) {
        write(broken);
        AppConfigManager later;
        CHECK(later.Load());
        CHECK_FALSE(later.Ai().Current());
        CHECK(later.TrainViews() == 2);
    }
}

TEST_CASE("The AI answers in the chat, and its changes are one step that can be undone") {
    using State = AgentChanges::State;
    ChatWorkspace w;
    auto& talk = w.ws->Chat().Talk();
    auto& ed = w.ws->State();
    const size_t engines = ed.project.engines.size();
    w.ai.Say({.calls = {{"scene.list"}}});
    w.ai.Say({.calls = {{"scene.add", {{"kind", "thruster"}, {"on", "Body"}}}, {"scene.add", {{"kind", "thruster"}, {"on", "Body"}}}}, .wait_ms = 100});
    w.ai.Say({.text = "Added **two** thrusters.", .wait_ms = 100});
    CHECK(talk.Ask("Add two thrusters", LookAtScreen(ed, {})));
    std::set<std::string> doing;
    CHECK(w.UntilAnswered([&] { doing.insert(talk.Who().Doing()); CHECK((!talk.Thinking() || ed.project.engines.size() == engines)); }));
    CHECK(doing.contains(core::Word("ai.doing.scene_read")));
    CHECK(doing.contains(core::Word("ai.doing.scene_change")));
    auto& answer = talk.Messages().back();
    CHECK(answer.text == "Added **two** thrusters.");
    CHECK(answer.changes.texts.size() == 2);
    CHECK(answer.changes.state == State::Done);
    CHECK(ed.project.engines.size() == engines + 2);
    ed.Undo();
    CHECK(ed.project.engines.size() == engines);
    w.Frames(1);
    CHECK(answer.changes.state == State::Undone);
    talk.Toggle(answer);
    CHECK(ed.project.engines.size() == engines + 2);
    CHECK(w.ai.Questions()[0].dump().find(core::Word("view.scene")) != std::string::npos);

    // What the user typed and what the AI did are kept apart.
    CHECK(talk.Ask("/settings.set item=Main_Engine name=\"Max Force\" value=5", {}));
    w.Frames(2);
    CHECK_FALSE(talk.Messages()[1].changes.can_set);
    CHECK(talk.Messages()[3].changes.can_set);
    talk.Toggle(talk.Messages()[3]);
    w.Frames(1);
    CHECK(talk.Messages()[1].changes.can_set);

    // A failure is said in the chat.
    const uint64_t version = ed.Version();
    w.ai.Say({.calls = {{"scene.add", {{"kind", "box"}}}}});
    w.ai.Say({.status = 402});
    CHECK(talk.Ask("And a box", {}));
    CHECK(w.UntilAnswered());
    CHECK(talk.Messages().back().text == ProblemText({AiError::NoCredit}, w.config.Ai().Current()));
    CHECK(talk.Messages().back().changes.texts.empty());
    CHECK(ed.Version() == version);

    // Stopped.
    w.ai.Say({.text = "late", .wait_ms = 1000});
    CHECK(talk.Ask("Slow", {}));
    w.Frames(3);
    talk.Stop();
    const size_t said = talk.Messages().size();
    w.Frames(30);
    CHECK(talk.Messages().size() == said);
}
