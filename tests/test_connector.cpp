#include "agent/connector/connector.h"
#include "agent/loop.h"
#include "tests/agent_helpers.h"
#include "tests/fake_ai.h"

#include <doctest/doctest.h>

using namespace boron;
using agent::AiError;
using agent::Connector;
using agent::Loop;
using agent::Provider;
using nlohmann::json;
using tests::FakeAi;
using tests::Until;

namespace {

// Keeps nothing and gives nothing away, like a user who says no.
class LockedStore : public security::SecretStore {
public:
    security::Kept Save(std::string_view, std::string_view) override { return security::Kept::No; }
    security::Secret Read(std::string_view) override { return {.state = security::Secret::State::Refused}; }
    bool Remove(std::string_view) override { return false; }
};

Loop::Done Wait(Loop& loop) {
    std::optional<Loop::Done> done;
    REQUIRE(Until([&] { return (done = loop.Poll()).has_value(); }));
    return std::move(*done);
}

const Provider& Of(const char* id) { return *agent::FindProvider(id); }

}  // namespace

TEST_CASE("Each provider has its own fixed, encrypted address") {
    CHECK(agent::Providers().size() == 5);
    for (const Provider& p : agent::Providers()) {
        CAPTURE(p.id);
        CHECK(std::string(p.address).starts_with("https://"));
        CHECK_FALSE(std::string(p.address).ends_with("/"));
        CHECK(std::string(p.key_page).starts_with("https://"));
        CHECK(p.good_models.size() > 0);
        CHECK(internet::IsAllowed(p.format().AskForModels({p.address, "key"})));
        CHECK(p.format().AskForModels({p.address, "key"}).url.find("key") == std::string::npos);
    }
    CHECK_FALSE(agent::FindProvider("other"));
}

TEST_CASE("Connecting checks the key with the list of models, and keeps it only when it works") {
    for (const Provider& p : agent::Providers()) {
        CAPTURE(p.id);
        FakeAi ai;
        const auto store = security::MemoryStore();
        Connector c(store, ai.server.Address());
        int changes = 0;
        c.OnChange([&] { ++changes; });
        CHECK_FALSE(tests::ConnectTo(c, p, "wrong"));
        CHECK(c.LastProblem().error == AiError::WrongKey);
        CHECK(c.LastProblem().detail.find("wrong") == std::string::npos);
        CHECK(c.ProblemOf() == &p);
        CHECK_FALSE(tests::ConnectTo(c, p, "  "));
        CHECK_FALSE(tests::ConnectTo(c, p, "a\nb"));
        CHECK(c.LastProblem().error == AiError::WrongKey);
        CHECK_FALSE(c.Current());
        CHECK(changes == 0);
        CHECK(store->Read(p.id).state == security::Secret::State::None);

        CHECK(tests::ConnectTo(c, p, std::string("  ") + FakeAi::kKey + "\n"));
        CHECK(c.Current() == &p);
        CHECK(changes == 1);
        CHECK(store->Read(p.id).value == FakeAi::kKey);
        const auto* account = c.AccountOf(p);
        REQUIRE(account);
        CHECK(account->key_end == "WXYZ");
        CHECK(account->model == *p.good_models.begin());
        CHECK(c.Models(p).size() == 2);  // those for pictures and the like are left out
        c.SetModel(p, c.Models(p).back());
        CHECK(c.AccountOf(p)->model == c.Models(p).back().id);
        const auto known = c.Known();

        // The next time Boron opens.
        Connector later(store, ai.server.Address());
        later.Remember(known);
        CHECK(later.Current() == &p);
        CHECK(later.Models(p).empty());
        later.LoadModels(p);
        CHECK(Until([&] { later.Update(); return !later.Busy(); }));
        CHECK(later.Models(p).size() == 2);
        CHECK(later.Known() == known);  // the chosen model stays
        CHECK(later.Disconnect(p));
        CHECK_FALSE(later.Current());
        CHECK(store->Read(p.id).state == security::Secret::State::None);
    }
}

TEST_CASE("Several can be connected, and one of them answers") {
    FakeAi ai;
    Connector c(security::MemoryStore(), ai.server.Address());
    CHECK(tests::ConnectTo(c, Of("claude")));
    CHECK(tests::ConnectTo(c, Of("gemini")));
    CHECK(c.Current() == &Of("gemini"));
    c.Use(Of("grok"));  // not connected
    CHECK(c.Current() == &Of("gemini"));
    c.Use(Of("claude"));
    CHECK(c.Current() == &Of("claude"));
    c.Disconnect(Of("claude"));
    CHECK(c.Current() == &Of("gemini"));
    c.Remember({.provider = "other", .connected = {{"other", {}}, {"grok", {}}}});  // of a newer Boron
    CHECK(c.Current() == &Of("grok"));
    CHECK(c.Known().connected.size() == 1);
}

TEST_CASE("A question becomes tools, their answers and one change, in every format") {
    for (const Provider& p : agent::Providers()) {
        CAPTURE(p.id);
        FakeAi ai;
        Connector c(security::MemoryStore(), ai.server.Address());
        REQUIRE(tests::ConnectTo(c, p));
        tests::PlainProject project;
        Loop loop(c, project);
        ai.Say({.text = "Let me look.", .calls = {{"scene.list"}, {"scene.fly"}}});
        ai.Say({.calls = {{"scene.add", {{"kind", "box"}}}, {"scene.add", {{"kind", "nonsense"}}}}});
        ai.Say({.text = "Added a **box**."});
        loop.Ask("Add a box", "Open: 3D Viewport");
        auto done = Wait(loop);
        CHECK_FALSE(done.problem);
        CHECK(done.text == "Added a **box**.");
        CHECK(done.tools.Changes().size() == 1);
        CHECK(project.steps == 0);  // that is up to who asked
        CHECK(done.tools.Apply().empty());
        CHECK(project.steps == 1);

        const auto asked = ai.Questions();
        REQUIRE(asked.size() == 3);
        const std::string first = asked[0].dump(), last = asked[2].dump();
        CHECK(first.find("Open: 3D Viewport") != std::string::npos);
        CHECK(first.find("scene_add") != std::string::npos);
        CHECK(first.find("scene.add") == std::string::npos);  // not everyone allows the dot
        CHECK(first.find("reinforcement learning") != std::string::npos);
        CHECK(last.find("no tool called") != std::string::npos);
        // Everything that came is sent back as it was, also what is not for us, and what was sent before never changes.
        size_t sealed = 0;
        for (size_t at = 0; (at = last.find("sealed", at)) != std::string::npos; ++at) ++sealed;
        CHECK(sealed >= 2);
        const char* list = p.id == std::string("claude") ? "messages" : p.id == std::string("gemini") ? "contents" : "input";
        for (size_t i = 1; i < asked.size(); ++i) {
            CHECK(asked[i][list].size() > asked[i - 1][list].size());
            for (size_t k = 0; k < asked[i - 1][list].size(); ++k) CHECK(asked[i][list][k] == asked[i - 1][list][k]);
            for (const auto& [name, value] : asked[i].items()) if (name != list) CHECK(value == asked[0][name]);
        }
        for (const auto& a : ai.server.All()) {
            CHECK(a.path.find(FakeAi::kKey) == std::string::npos);
            CHECK(a.body.find(FakeAi::kKey) == std::string::npos);
        }
        // The next question knows what was said.
        loop.Ask("Thanks", "");
        CHECK(Wait(loop).text == "Hello.");
        CHECK(ai.Questions().back().dump().find("Added a **box**.") != std::string::npos);
    }
}

TEST_CASE("Tool answers go back in the shape that each format wants") {
    const std::vector<agent::Turn> turns = {{.text = "Q"}, {.who = agent::Turn::Who::Ai, .text = "A"}, {.who = agent::Turn::Who::Tools, .outputs = {{"id1", "scene.add", "yes"}, {"id2", "scene.list", "no", false}}}};
    const auto body = [&](const char* id) {
        const auto request = Of(id).format().Ask({"https://a", "k"}, {.model = "m", .instructions = "I", .tools = agent::AllTools(), .turns = turns});
        return json::parse(request.body);
    };
    const json claude = body("claude");
    CHECK(claude["messages"][2] == json::parse(R"({"role":"user","content":[{"type":"tool_result","tool_use_id":"id1","content":"yes"},{"type":"tool_result","tool_use_id":"id2","content":"no","is_error":true}]})"));
    CHECK(claude["system"] == "I");
    CHECK(claude["max_tokens"].get<int>() >= 8000);
    CHECK_FALSE(claude.contains("temperature"));
    CHECK_FALSE(claude.contains("tool_choice"));
    const json gemini = body("gemini");
    CHECK(gemini["contents"][2] == json::parse(R"({"role":"user","parts":[{"functionResponse":{"id":"id1","name":"scene_add","response":{"result":"yes"}}},{"functionResponse":{"id":"id2","name":"scene_list","response":{"error":"no"}}}]})"));
    CHECK(gemini["contents"][1]["role"] == "model");
    for (const char* id : {"chatgpt", "grok", "deepseek"}) {
        const json b = body(id);
        CHECK(b["store"] == false);
        CHECK(b["input"][2] == json::parse(R"({"type":"function_call_output","call_id":"id1","output":"yes"})"));
        CHECK(b["tools"][0]["type"] == "function");
        CHECK(b["tools"][0].contains("strict") == (id == std::string("chatgpt")));
    }
    for (const auto& tool : claude["tools"]) {
        const std::string name = tool["name"];
        CHECK(name.size() <= 64);
        CHECK(name.find_first_not_of("abcdefghijklmnopqrstuvwxyz_") == std::string::npos);
        CHECK(tool["input_schema"]["type"] == "object");
        for (const auto& [input, about] : tool["input_schema"]["properties"].items()) CHECK_FALSE(about["description"].get<std::string>().empty());
    }
}

TEST_CASE("Each format reads what its provider means by no") {
    struct Case { const char* id; int status; const char* body; AiError is; };
    const Case cases[] = {
        {"claude", 401, R"({"type":"error","error":{"type":"authentication_error","message":"x"}})", AiError::WrongKey},
        {"claude", 402, R"({"error":{"type":"billing_error"}})", AiError::NoCredit},
        {"claude", 400, R"({"error":{"type":"invalid_request_error","message":"Your credit balance is too low"}})", AiError::NoCredit},
        {"claude", 400, R"({"error":{"type":"invalid_request_error","message":"prompt is too long: 9 tokens"}})", AiError::TooLong},
        {"claude", 400, R"({"error":{"type":"invalid_request_error","message":"other"}})", AiError::Other},
        {"claude", 404, R"({"error":{"type":"not_found_error"}})", AiError::ModelNotFound},
        {"claude", 429, R"({"error":{"type":"rate_limit_error"}})", AiError::TooManyRequests},
        {"claude", 429, R"({"error":{"type":"rate_limit_error","details":{"error_code":"enforced_spend_limit_reached"}}})", AiError::NoCredit},
        {"claude", 529, R"({"error":{"type":"overloaded_error"}})", AiError::Busy},
        {"chatgpt", 401, R"({"error":{"message":"Incorrect API key provided","code":"invalid_api_key"}})", AiError::WrongKey},
        {"chatgpt", 429, R"({"error":{"type":"insufficient_quota","code":"credit_balance_exhausted"}})", AiError::NoCredit},
        {"chatgpt", 429, R"({"error":{"code":"project_spend_limit_exceeded"}})", AiError::NoCredit},
        {"chatgpt", 429, R"({"error":{"type":"tokens","code":"rate_limit_exceeded"}})", AiError::TooManyRequests},
        {"chatgpt", 400, R"({"error":{"code":"context_length_exceeded"}})", AiError::TooLong},
        {"chatgpt", 404, R"({"error":{"code":"model_not_found"}})", AiError::ModelNotFound},
        {"chatgpt", 503, R"({"error":{"code":"server_is_overloaded","type":"service_unavailable_error"}})", AiError::Busy},
        {"grok", 400, R"({"code":"invalid argument","error":"Incorrect API key provided"})", AiError::WrongKey},
        {"grok", 403, R"({"code":"no permission","error":"Your team has no credits"})", AiError::NoCredit},
        {"grok", 403, R"({"error":"blocked"})", AiError::NotAllowed},
        {"deepseek", 401, R"({"error":{"message":"Authentication Fails","type":"authentication_error"}})", AiError::WrongKey},
        {"deepseek", 402, R"({"error":{"message":"Insufficient Balance"}})", AiError::NoCredit},
        {"deepseek", 429, R"({"error":{"message":"x"}})", AiError::TooManyRequests},
        {"deepseek", 503, "", AiError::Busy},
        {"deepseek", 400, R"({"error":{"message":"This model's maximum context length is 1048576 tokens"}})", AiError::TooLong},
        {"deepseek", 422, R"({"error":{"message":"x"}})", AiError::Other},
        {"gemini", 400, R"([{"error":{"code":400,"message":"API key not valid.","status":"INVALID_ARGUMENT"}}])", AiError::WrongKey},
        {"gemini", 401, R"({"error":{"message":"x"}})", AiError::WrongKey},
        {"gemini", 403, R"({"error":{"message":"Billing is disabled"}})", AiError::NoCredit},
        {"gemini", 429, R"({"error":{"status":"RESOURCE_EXHAUSTED"}})", AiError::TooManyRequests},
        {"gemini", 503, "", AiError::Busy},
    };
    for (const auto& c : cases) {
        CAPTURE(c.id);
        CAPTURE(c.body);
        const json body = json::parse(c.body, nullptr, false);
        CHECK(Of(c.id).format().ReadError(c.status, body.is_discarded() ? json() : body).error == c.is);
    }
    const auto answer = [](const char* id, const char* body) { return Of(id).format().ReadAnswer(json::parse(body), agent::AllTools()).problem.error; };
    CHECK(answer("claude", R"({"content":[],"stop_reason":"refusal"})") == AiError::Refused);
    CHECK(answer("claude", R"({"content":[{"type":"text","text":"a"}],"stop_reason":"max_tokens"})") == AiError::CutShort);
    CHECK(answer("claude", "[]") == AiError::Unreadable);
    CHECK(answer("gemini", R"({"promptFeedback":{"blockReason":"SAFETY"}})") == AiError::Refused);
    CHECK(answer("gemini", R"({"candidates":[{"finishReason":"MAX_TOKENS"}]})") == AiError::CutShort);
    CHECK(answer("gemini", R"({"candidates":[{"finishReason":"MALFORMED_FUNCTION_CALL"}]})") == AiError::Unreadable);
    CHECK(answer("chatgpt", R"({"status":"incomplete","incomplete_details":{"reason":"max_output_tokens"},"output":[]})") == AiError::CutShort);
    CHECK(answer("chatgpt", R"({"output":[{"type":"message","content":[{"type":"refusal","refusal":"no"}]}]})") == AiError::Refused);
    CHECK(answer("grok", "{}") == AiError::Unreadable);
}

TEST_CASE("A question that fails leaves nothing behind") {
    FakeAi ai;
    Connector c(security::MemoryStore(), ai.server.Address());
    tests::PlainProject project;
    Loop loop(c, project);
    loop.Ask("Hello", "");
    CHECK(Wait(loop).problem.error == AiError::NotConnected);
    REQUIRE(tests::ConnectTo(c, Of("claude")));

    // Halfway, after it changed something.
    ai.Say({.calls = {{"scene.add", {{"kind", "box"}}}}});
    ai.Say({.status = 429, .body = R"({"error":{"type":"rate_limit_error","message":"slow"}})"});
    loop.Ask("Add a box", "");
    auto done = Wait(loop);
    CHECK(done.problem.error == AiError::TooManyRequests);
    CHECK(done.tools.Changes().empty());
    ai.Say({.body = "not json"});
    loop.Ask("Again", "");
    CHECK(Wait(loop).problem.error == AiError::Unreadable);
    // Stopped.
    ai.Say({.text = "late", .wait_ms = 2000});
    loop.Ask("Slow one", "");
    CHECK_FALSE(loop.Poll());
    CHECK(Until([&] { loop.Poll(); return ai.Questions().size() == 4; }));
    loop.Stop();
    CHECK_FALSE(loop.Poll());
    loop.Ask("Now", "");
    CHECK(Wait(loop).text == "Hello.");
    CHECK(ai.Questions().back()["messages"].size() == 1);

    // One that never gets done.
    for (int i = 0; i < 30; ++i) ai.Say({.calls = {{"scene.list"}}});
    loop.Ask("Forever", "");
    CHECK(Wait(loop).problem.error == AiError::TooManySteps);
    CHECK(ai.Questions().size() == 5 + Loop::kMostRounds + 1);
}

TEST_CASE("Someone busy is asked again, and nobody else") {
    FakeAi ai;
    Connector c(security::MemoryStore(), ai.server.Address());
    REQUIRE(tests::ConnectTo(c, Of("claude")));
    tests::PlainProject project;
    Loop loop(c, project);
    ai.Say({.status = 529});
    loop.Ask("Hello", "");
    CHECK(Wait(loop).text == "Hello.");
    CHECK(ai.Questions().size() == 2);
    ai.Say({.status = 402});
    loop.Ask("Hello", "");
    CHECK(Wait(loop).problem.error == AiError::NoCredit);
    CHECK(ai.Questions().size() == 3);
}

TEST_CASE("Another AI goes on with the conversation, without the sealed parts of the first") {
    FakeAi ai;
    Connector c(security::MemoryStore(), ai.server.Address());
    REQUIRE(tests::ConnectTo(c, Of("claude")));
    tests::PlainProject project;
    Loop loop(c, project);
    ai.Say({.calls = {{"scene.list"}}});
    ai.Say({.text = "It is empty."});
    loop.Ask("What is there?", "");
    Wait(loop);
    REQUIRE(tests::ConnectTo(c, Of("chatgpt")));
    loop.Ask("Sure?", "");
    CHECK(Wait(loop).text == "Hello.");
    const json asked = ai.Questions().back();
    CHECK(asked["input"].size() == 3);
    CHECK(asked["input"][1] == json{{"role", "assistant"}, {"content", "It is empty."}});
    CHECK(asked.dump().find("sealed") == std::string::npos);
    // With another key of the same provider too.
    REQUIRE(tests::ConnectTo(c, Of("chatgpt")));
    loop.Ask("Really?", "");
    Wait(loop);
    CHECK(ai.Questions().back().dump().find("sealed") == std::string::npos);
}

TEST_CASE("Without the key, or without a connection, it says so") {
    FakeAi ai;
    Connector c(std::make_shared<LockedStore>(), ai.server.Address());
    CHECK_FALSE(tests::ConnectTo(c, Of("claude")));
    CHECK(c.LastProblem().error == AiError::KeyLocked);
    c.Remember({.provider = "claude", .connected = {{"claude", {.model = "claude-opus-5-6"}}}});
    tests::PlainProject project;
    Loop loop(c, project);
    loop.Ask("Hello", "");
    CHECK(Wait(loop).problem.error == AiError::KeyLocked);
    CHECK(ai.Questions().empty());
    CHECK_FALSE(c.Disconnect(Of("claude")));
    CHECK(c.Current());

    // An address that is not on this computer is not used, whatever it is.
    for (const char* address : {"https://example.com", "http://example.com", "nonsense"}) {
        Connector other(security::MemoryStore(), address);
        CHECK_FALSE(tests::ConnectTo(other, Of("grok")));
        CHECK(other.LastProblem().error == AiError::Offline);
    }
}
