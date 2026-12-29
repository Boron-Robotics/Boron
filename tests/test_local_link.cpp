#include "local_link/caller.h"
#include "local_link/host.h"
#include "local_link/note.h"
#include "tests/training_helpers.h"

#include <doctest/doctest.h>

#include <fstream>
#include <functional>
#include <future>
#include <thread>

using namespace boron::local_link;
using namespace std::chrono_literals;
using boron::tests::TempFolder;
using State = Caller::State;

namespace {

bool Soon(const std::function<bool()>& what) {
    for (int i = 0; i < 300; ++i, std::this_thread::sleep_for(10ms)) if (what()) return true;
    return false;
}
std::optional<Host::Request> SoonNext(Host& host) {
    std::optional<Host::Request> out;
    Soon([&] { return (out = host.Next()).has_value(); });
    return out;
}

}  // namespace

TEST_CASE("Two programs can talk, whichever starts first") {
    const TempFolder dir;
    Caller caller(dir.path / "link", "Some App");
    CHECK(caller.Ask("hello", 1s).state == State::NobodyThere);
    auto host = Host::Open(dir.path / "link");
    REQUIRE(host);
    CHECK_FALSE(host->Next());
    CHECK(host->Connected().empty());
    const std::string longer(3'000'000, 'x');
    for (const std::string& text : {std::string("hello\nyou"), std::string(), longer}) {
        auto reply = std::async(std::launch::async, [&] { return caller.Ask(text, 10s); });
        const auto request = SoonNext(*host);
        REQUIRE(request);
        CHECK(request->from == "Some App");
        CHECK(request->text == text);
        host->Answer(request->id, "you said " + text);
        const auto got = reply.get();
        CHECK(got.state == State::Fine);
        CHECK(got.text == "you said " + text);
    }
    CHECK(host->Connected() == std::vector<std::string>{"Some App"});

    host.reset();
    CHECK(std::filesystem::is_empty(dir.path / "link"));
    CHECK(caller.Ask("hello", 1s).state == State::NobodyThere);
    host = Host::Open(dir.path / "link");
    CHECK(caller.Connect() == State::Fine);  // it finds the new one by itself
}

TEST_CASE("Several callers get their own answers") {
    const TempFolder dir;
    const auto host = Host::Open(dir.path);
    REQUIRE(host);
    std::vector<std::future<std::string>> replies;
    for (int i = 0; i < 5; ++i) {
        replies.push_back(std::async(std::launch::async, [&, i] {
            Caller caller(dir.path, "App " + std::to_string(i));
            return caller.Ask("from " + std::to_string(i), 10s).text;
        }));
    }
    for (int i = 0; i < 5; ++i) {
        const auto request = SoonNext(*host);
        REQUIRE(request);
        host->Answer(request->id, request->text + " " + request->from);
    }
    for (int i = 0; i < 5; ++i) CHECK(replies[static_cast<size_t>(i)].get() == "from " + std::to_string(i) + " App " + std::to_string(i));
    CHECK(Soon([&] { return host->Connected().empty(); }));
}

TEST_CASE("Nobody gets in without the secret") {
    const TempFolder dir;
    const auto host = Host::Open(dir.path);
    REQUIRE(host);
    const auto notes = NotesIn(dir.path);
    REQUIRE(notes.size() == 1);
    CHECK(notes[0].note.secret.size() == 64);
    for (const std::string& hello : {std::string("wrong\nApp"), std::string("\nApp"), notes[0].note.secret, notes[0].note.secret.substr(1) + "0\nApp", std::string(5000, 'x')}) {
        Line line(Socket::Connect(notes[0].note.socket));
        REQUIRE(line);
        line.Send(hello);
        CHECK_FALSE(line.Receive(3s));
        CHECK_FALSE(line);
    }
    CHECK(host->Connected().empty());
    CHECK_FALSE(host->Next());
#if !defined(_WIN32)
    using std::filesystem::perms;
    const auto others = perms::group_all | perms::others_all;
    for (const auto& file : {dir.path, notes[0].file, notes[0].note.socket}) CHECK((std::filesystem::status(file).permissions() & others) == perms::none);
#endif
}

TEST_CASE("Two hosts are too many, and what a crash left behind is no host") {
    const TempFolder dir;
    std::ofstream(dir.path / "old.note") << (dir.path / "gone.sock").string() << "\nsecret\n";
    std::ofstream(dir.path / "broken.note") << "x";
    Caller caller(dir.path, "App");
    CHECK(caller.Connect() == State::NobodyThere);
    auto first = Host::Open(dir.path);
    REQUIRE(first);
    CHECK_FALSE(std::filesystem::exists(dir.path / "old.note"));
    CHECK(caller.Connect() == State::Fine);
    auto second = Host::Open(dir.path);
    REQUIRE(second);
    CHECK(caller.Ask("which one?", 1s).state == State::Several);
    first.reset();
    CHECK(caller.Connect() == State::Fine);
}

TEST_CASE("A request that nobody waits for any more is left out") {
    const TempFolder dir;
    auto host = Host::Open(dir.path);
    REQUIRE(host);
    Caller caller(dir.path, "App");
    CHECK(caller.Ask("too slow", 50ms).state == State::NoAnswer);
    CHECK(Soon([&] { return host->Connected().empty(); }));
    CHECK_FALSE(host->Next());
    // Closing ends a question that waits, at once.
    auto reply = std::async(std::launch::async, [&] { return caller.Ask("closing", 20s); });
    REQUIRE(SoonNext(*host));
    const auto start = std::chrono::steady_clock::now();
    host.reset();
    CHECK(reply.get().state == State::Lost);
    CHECK(std::chrono::steady_clock::now() - start < 2s);
}

TEST_CASE("A long path is no problem") {
    const TempFolder dir;
    const auto folder = dir.path / std::string(90, 'a') / std::string(90, 'b');
    const auto host = Host::Open(folder);
    REQUIRE(host);
    CHECK(Caller(folder, "App").Connect() == State::Fine);
}
