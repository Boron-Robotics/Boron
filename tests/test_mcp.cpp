#include "agent/tool_list.h"
#include "core/process.h"
#include "core/text.h"
#include "mcp/door.h"
#include "mcp/server.h"
#include "tests/agent_helpers.h"
#include "tests/config_folder.h"
#include "tests/training_helpers.h"

#include <future>
#include <thread>

using namespace boron;
using namespace std::chrono_literals;
using nlohmann::json;
using boron::tests::PlainProject;
using boron::tests::TempFolder;

namespace {

mcp::Server Silent() {
    return mcp::Server(agent::AllTools(), [](const agent::Tool& tool, const json& inputs) { return mcp::ToolReply{tool.FullName() != "scene.remove", tool.FullName() + inputs.dump()}; });
}
json Ask(mcp::Server& server, const json& message) {
    const auto line = server.Answer(message.dump());
    REQUIRE(line);
    CHECK(line->find('\n') == std::string::npos);
    return json::parse(*line);
}
json Request(int id, const char* method, json params = json::object()) { return {{"jsonrpc", "2.0"}, {"id", id}, {"method", method}, {"params", std::move(params)}}; }

}  // namespace

TEST_CASE("An app is welcomed, and learns what Boron is") {
    auto server = Silent();
    CHECK(server.App().empty());
    const json hello = Ask(server, Request(1, "initialize", {{"protocolVersion", "2025-06-18"}, {"capabilities", json::object()}, {"clientInfo", {{"name", "claude-code"}, {"version", "2"}}}}));
    CHECK(hello["jsonrpc"] == "2.0");
    CHECK(hello["id"] == 1);
    CHECK(hello["result"]["protocolVersion"] == "2025-06-18");
    CHECK(hello["result"]["capabilities"].contains("tools"));
    CHECK(hello["result"]["serverInfo"]["name"] == "boron");
    CHECK(hello["result"]["instructions"].get<std::string>().find("x points ahead") != std::string::npos);
    CHECK(server.App() == "Claude Code");
    CHECK_FALSE(server.Answer(R"({"jsonrpc":"2.0","method":"notifications/initialized"})"));
    // One from the future gets the newest that we know.
    CHECK(Ask(server, Request(2, "initialize", {{"protocolVersion", "2099-01-01"}, {"clientInfo", {{"name", "x"}, {"title", "My App"}}}}))["result"]["protocolVersion"] == "2025-11-25");
    CHECK(server.App() == "My App");
    Ask(server, Request(3, "initialize"));
    CHECK(server.App() == "Another App");
    CHECK(Ask(server, Request(4, "ping"))["result"] == json::object());
}

TEST_CASE("Every tool of Boron is offered to apps") {
    auto server = Silent();
    const json list = Ask(server, Request(1, "tools/list"))["result"]["tools"];
    REQUIRE(list.size() == agent::AllTools().size());
    for (size_t i = 0; i < list.size(); ++i) {
        const auto& tool = agent::AllTools()[i];
        CHECK(list[i]["name"] == std::string(core::NameOf(tool.area)) + "_" + tool.name);
        CHECK_FALSE(list[i]["description"].get<std::string>().empty());
        CHECK(list[i]["inputSchema"]["type"] == "object");
        CHECK(list[i]["annotations"]["readOnlyHint"] == !tool.changes);
    }
    const json done = Ask(server, Request(2, "tools/call", {{"name", "scene_read"}, {"arguments", {{"item", "Body"}}}}))["result"];
    CHECK(done["isError"] == false);
    CHECK(done["content"][0]["type"] == "text");
    CHECK(done["content"][0]["text"] == R"(scene.read{"item":"Body"})");
    CHECK(Ask(server, Request(3, "tools/call", {{"name", "scene_list"}}))["result"]["content"][0]["text"] == "scene.list{}");
    CHECK(Ask(server, Request(4, "tools/call", {{"name", "scene_remove"}, {"arguments", {{"item", "x"}}}}))["result"]["isError"] == true);
}

TEST_CASE("Messages that make no sense are answered, and never the end") {
    auto server = Silent();
    CHECK(Ask(server, Request(1, "tools/call", {{"name", "rm_rf"}}))["error"]["code"] == -32602);
    CHECK(Ask(server, Request(1, "resources/list"))["error"]["code"] == -32601);
    CHECK(json::parse(*server.Answer("{broken"))["error"]["code"] == -32700);
    for (const char* line : {"[]", "3", "{}", R"({"id":1})", R"({"id":1,"method":7})"}) CHECK(json::parse(*server.Answer(line))["error"]["code"] == -32600);
    for (const char* line : {"", "  \r", R"({"jsonrpc":"2.0","id":5,"result":{}})"}) CHECK_FALSE(server.Answer(line));
    CHECK(Ask(server, {{"id", "a"}, {"method", "ping"}, {"params", json::array()}})["id"] == "a");
    CHECK(Ask(server, json::array({Request(1, "ping"), {{"method", "x"}}, Request(2, "ping")})).size() == 2);
    CHECK(server.Answer("{\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"\xff\"}}"));
}

TEST_CASE("An app changes the open project through the real boron_mcp") {
    const TempFolder dir;
    PlainProject project;
    core::RenameEntity(project.p, tests::AddPart(project.p), "Body");
    const tests::ConfigFolder settings(dir.path);  // the program finds the same place through this
    const auto place = mcp::MeetingPlace();
    std::string err;
    const auto app = core::Worker::Start(BORON_MCP, {}, dir.path / "log", err);
    REQUIRE_MESSAGE(app, err);
    CHECK(place == dir.path / "link");

    mcp::Door door(place);
    CHECK_FALSE(door.IsOpen());
    std::string from;
    // Sends one, and lets Boron work until the answer is there.
    const auto ask = [&](const json& message) {
        const std::string line = message.dump() + "\n";
        CHECK(app->Write(line.data(), line.size()));
        auto answer = std::async(std::launch::async, [&] {
            std::string out;
            for (char c = 0; app->Read(&c, 1, 20) == core::Worker::Got::All && c != '\n';) out += c;
            return out;
        });
        while (answer.wait_for(2ms) != std::future_status::ready) {
            door.Serve([&](const std::string& who, const agent::ToolCall& call) {
                from = who;
                const auto result = project.Run(call.tool, call.inputs);
                return mcp::ToolReply{result.ok, result.text + result.change};
            });
        }
        return json::parse(answer.get());
    };
    const auto call = [&](const char* tool, json inputs) { return ask(Request(9, "tools/call", {{"name", tool}, {"arguments", std::move(inputs)}}))["result"]; };

    CHECK(ask(Request(1, "initialize", {{"protocolVersion", "2025-06-18"}, {"clientInfo", {{"name", "antigravity"}}}}))["result"]["serverInfo"]["name"] == "boron");
    CHECK(ask(Request(2, "tools/list"))["result"]["tools"].size() == agent::AllTools().size());
    // Boron is not there yet.
    const json nobody = call("scene_list", json::object());
    CHECK(nobody["isError"] == true);
    CHECK(nobody["content"][0]["text"] == core::Word("mcp.not_running"));

    REQUIRE(door.Open(true));
    // It shows up by itself.
    for (int i = 0; i < 500 && door.Apps().empty(); ++i) std::this_thread::sleep_for(10ms);
    CHECK(door.Apps() == std::vector<std::string>{"Antigravity"});
    const json added = call("scene_add", {{"kind", "thruster"}, {"on", "Body"}, {"name", "Main_Engine"}});
    CHECK(added["isError"] == false);
    CHECK(from == "Antigravity");
    CHECK(project.p.engines.size() == 1);
    CHECK(call("scene_add", {{"kind", "spoon"}})["isError"] == true);

    CHECK(door.Open(false));
    CHECK(call("scene_list", json::object())["content"][0]["text"] == core::Word("mcp.not_running"));
    CHECK(door.Apps().empty());
}
