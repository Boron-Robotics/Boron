#include "agent/command.h"
#include "core/file_io.h"
#include "core/text.h"
#include "studio/agent/tool_agent.h"
#include "tests/agent_helpers.h"

#include <filesystem>
#include <set>
#include <stdexcept>

using namespace boron;
using namespace boron::agent;
using boron::tests::PlainProject;

namespace {

// Tools only for these tests.
constexpr ToolInput kName[] = {{"name", "field.name"}};
constexpr ToolInput kMany[] = {{"kind", "field.kind", InputKind::Text, true, [] { return std::vector<std::string>{"Goal Zone", "Box"}; }},
                               {"at", "field.position", InputKind::Point, false},
                               {"mass", "field.mass", InputKind::Number, false}};
constexpr Tool kTools[] = {
    {ToolArea::Scene, "rename", "field.name", kName, true, [](const Workplace& at, const Inputs& in) {
        if (at.project.robot_name == in.Text("name")) return Failed("It has that name");
        at.project.robot_name = in.Text("name");
        return Changed("Renamed to " + in.Text("name"));
    }},
    {ToolArea::Scene, "add", "field.name", kName, true, [](const Workplace& at, const Inputs& in) {
        at.project.robot_name += in.Text("name");
        return Changed("Added " + in.Text("name"));
    }},
    {ToolArea::Scene, "show", "field.kind", kMany, false, [](const Workplace& at, const Inputs& in) {
        at.project.robot_name = "oops";  // reading keeps nothing
        return Answer(in.Text("kind") + (in.Point("at") ? " at " + std::to_string(static_cast<int>((*in.Point("at"))[1])) : "") + (in.Number("mass") ? " heavy" : ""));
    }},
    {ToolArea::Scene, "throw", "field.name", {}, false, [](const Workplace&, const Inputs&) -> ToolResult { throw std::runtime_error("broken"); }},
};

std::string Typed(ToolRunner& runner, std::string_view text) { return RunCommand(runner, text, kTools).text; }

}  // namespace

TEST_CASE("The tools of a request work on a copy, and become one step") {
    PlainProject project;
    project.p.robot_name = "A";
    ToolRunner runner(project, kTools);
    CHECK(runner.Run({"scene.add", {{"name", "B"}}}).ok);
    CHECK(runner.Run({"scene.add", {{"name", "C"}}}).ok);
    CHECK_FALSE(runner.Run({"scene.rename", {{"name", "ABC"}}}).ok);  // it sees what the others did
    CHECK(runner.Changes() == std::vector<std::string>{"Added B", "Added C"});
    CHECK(project.p.robot_name == "A");
    CHECK(runner.Apply() == "");
    CHECK(project.p.robot_name == "ABC");
    CHECK(project.steps == 1);

    // Again after undo, on a project that is different by now.
    project.p.robot_name = "X";
    ++project.version;
    CHECK(runner.Apply() == "");
    CHECK(project.p.robot_name == "XBC");
    ToolRunner nothing(project, kTools);
    CHECK(nothing.Run({"scene.show", {{"kind", "box"}}}).ok);
    CHECK(nothing.Apply() == "");
    CHECK(project.steps == 2);
}

TEST_CASE("A suggestion that is no longer possible says why and changes nothing") {
    PlainProject project;
    ToolRunner runner(project, kTools);
    CHECK(runner.Run({"scene.rename", {{"name", "New"}}}).ok);
    project.p.robot_name = "New";
    ++project.version;
    CHECK(runner.Apply() == "It has that name");
    CHECK(project.steps == 0);
}

TEST_CASE("Tools get their inputs checked, and say how to do it right") {
    PlainProject project;
    ToolRunner runner(project, kTools);
    const auto run = [&](nlohmann::json inputs) { return runner.Run({"scene.show", std::move(inputs)}); };
    CHECK(run({{"kind", "goal_zone"}, {"at", "1, 2, 3"}, {"mass", "4"}}).text == "Goal Zone at 2 heavy");
    CHECK(run({{"kind", "Box"}, {"at", {1, 5, 3}}, {"mass", nullptr}}).text == "Box at 5");
    CHECK(run({{"kind", "Ball"}}).text == "`kind` cannot be Ball. Choose one of: Goal Zone, Box.");
    CHECK(run(nlohmann::json::object()).text == "`scene.show` also needs `kind`: Kind");
    CHECK(run({{"kind", "Box"}, {"size", 1}}).text == "`scene.show` has no input called size. It takes: kind, at, mass.");
    for (const nlohmann::json& bad : {nlohmann::json{{"kind", {1}}}, nlohmann::json{{"kind", "Box"}, {"at", "1, 2"}}, nlohmann::json{{"kind", "Box"}, {"mass", "heavy"}}, nlohmann::json(3)}) {
        CAPTURE(bad.dump());
        CHECK_FALSE(run(bad).ok);
    }
    CHECK_FALSE(runner.Run({"scene.nothing", {}}).ok);
    CHECK(runner.Run({"scene.throw", nullptr}).text == "`scene.throw` did not work: broken");
    CHECK_FALSE(runner.Run({"scene.throw", {{"a", 1}}}).ok);
    CHECK(runner.Changes().empty());
}

TEST_CASE("Tools can be typed") {
    CHECK(IsCommand("/help"));
    CHECK(IsCommand("  /scene.add kind=box"));
    CHECK_FALSE(IsCommand("What is 1/2?"));
    CHECK_FALSE(IsCommand("/ no"));
    CHECK_FALSE(IsCommand("/"));

    const auto call = std::get<ToolCall>(ReadCommand("/a.b  name=\"Max Force\" value=500\n at=\"1, 2, 3\" empty=\"\""));
    CHECK(call.tool == "a.b");
    CHECK(call.inputs == nlohmann::json{{"name", "Max Force"}, {"value", "500"}, {"at", "1, 2, 3"}, {"empty", ""}});
    CHECK(std::holds_alternative<std::string>(ReadCommand("/a.b name=\"open")));
    CHECK(std::holds_alternative<std::string>(ReadCommand("/a.b name")));
    CHECK(std::holds_alternative<std::string>(ReadCommand("/a.b =1")));
    CHECK(std::holds_alternative<std::string>(ReadCommand("/a.b n=1 n=2")));

    PlainProject project;
    ToolRunner runner(project, kTools);
    CHECK(Typed(runner, "/scene.show kind=box") == "Box");
    CHECK(Typed(runner, "/nothing").find("no tool called nothing") != std::string::npos);
    const std::string help = Typed(runner, "/help");
    for (const Tool& tool : kTools) CHECK(help.find("`/" + tool.FullName()) != std::string::npos);
    CHECK(Typed(runner, "/help scene.show").find("One of: Goal Zone, Box.") != std::string::npos);
    CHECK_FALSE(RunCommand(runner, "/help test.what", kTools).ok);
}

TEST_CASE("Every tool is complete, and nothing in the agent library knows the interface") {
    std::set<std::string> names;
    for (const Tool& tool : AllTools()) {
        const std::string name = tool.FullName();
        CAPTURE(name);
        CHECK(names.insert(name).second);
        CHECK(name.find_first_not_of("abcdefghijklmnopqrstuvwxyz._") == std::string::npos);  // what every AI accepts
        CHECK(core::AllTexts().contains(tool.about));
        CHECK(tool.run);
        std::set<std::string> inputs;
        bool optional = false;
        for (const auto& input : tool.inputs) {
            CAPTURE(input.name);
            CHECK(inputs.insert(input.name).second);
            CHECK(core::AllTexts().contains(input.about));
            CHECK((!input.needed || !optional));  // those that are needed come first
            optional = !input.needed;
            if (input.choices) CHECK_FALSE(input.choices().empty());
        }
    }
    for (const auto& entry : std::filesystem::recursive_directory_iterator(std::filesystem::path(BORON_SOURCE) / "agent")) {
        if (!entry.is_regular_file()) continue;
        std::string code, err;
        REQUIRE(core::ReadFile(entry.path(), code, err));
        CAPTURE(entry.path().string());
        CHECK(code.find("#include \"studio/") == std::string::npos);
        CHECK(code.find("imgui") == std::string::npos);
    }
}
