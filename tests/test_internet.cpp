#include "core/file_io.h"
#include "internet/client.h"
#include "tests/fake_server.h"

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

using namespace boron;
using internet::Failure;
using tests::FakeServer;
using namespace std::chrono_literals;

namespace {

internet::Reply WaitFor(internet::Call& call) {
    const auto end = std::chrono::steady_clock::now() + 10s;
    while (std::chrono::steady_clock::now() < end) {
        if (auto reply = call.Poll()) return *reply;
        std::this_thread::sleep_for(2ms);
    }
    FAIL("no answer");
    return {};
}

internet::Reply Get(internet::Request request) {
    auto call = internet::Send(std::move(request));
    return WaitFor(call);
}

}  // namespace

TEST_CASE("A request goes out with its headers and body, and its answer comes back whole") {
    const std::string large(300'000, 'x');
    FakeServer server([&](const FakeServer::Asked& a) -> FakeServer::Answer {
        if (a.path == "/large") return {.body = large};
        return {.status = 201, .body = a.method + " " + a.body, .headers = {"X-Tries-Left:  3 "}};
    });
    const auto reply = Get({.url = server.Address() + "/a?b=1", .headers = {{"X-Key", "secret"}, {"Content-Type", "application/json"}}, .body = "{\"n\":1}"});
    CHECK(reply.Ok());
    CHECK(reply.status == 201);
    CHECK(reply.body == "POST {\"n\":1}");
    CHECK(reply.HeaderValue("x-tries-left") == "3");
    CHECK(reply.HeaderValue("other").empty());
    const auto asked = server.All().at(0);
    CHECK(asked.path == "/a?b=1");
    CHECK(asked.headers.at("x-key") == "secret");
    CHECK(asked.headers.at("content-type") == "application/json");
    CHECK(Get({.url = server.Address()}).body == "GET ");
    CHECK(Get({.url = server.Address() + "/large", .body = large}).body == large);
    CHECK(server.All().back().body == large);
}

TEST_CASE("An answer that says no is an answer, and nothing is followed to another address") {
    FakeServer other([](const auto&) { return FakeServer::Answer{}; });
    FakeServer server([&](const FakeServer::Asked& a) -> FakeServer::Answer {
        if (a.path == "/moved") return {.status = 307, .headers = {"Location: " + other.Address()}};
        return {.status = 429, .body = "slow down"};
    });
    const auto no = Get({.url = server.Address()});
    CHECK(no.failure == Failure::None);
    CHECK_FALSE(no.Ok());
    CHECK(no.status == 429);
    CHECK(no.body == "slow down");
    CHECK(Get({.url = server.Address() + "/moved", .headers = {{"X-Key", "secret"}}}).status == 307);
    CHECK(other.All().empty());
}

TEST_CASE("Without an answer it says why") {
    std::string gone;
    {
        FakeServer server([](const FakeServer::Asked& a) -> FakeServer::Answer {
            if (a.path == "/slow") return {.wait_ms = 5000};
            if (a.path == "/large") return {.body = std::string(5000, 'x')};
            return {.hang_up = true};
        });
        gone = server.Address();
        CHECK(Get({.url = gone + "/slow", .answer_within = 100ms}).failure == Failure::TimedOut);
        CHECK(Get({.url = gone + "/large", .max_bytes = 1000}).failure == Failure::TooLarge);
        CHECK(Get({.url = gone}).failure == Failure::NoConnection);
        // Encrypted is asked for, and the other side cannot do it.
        CHECK(Get({.url = "https" + gone.substr(4)}).failure == Failure::NotSecure);
    }
    CHECK(Get({.url = gone}).failure == Failure::NoConnection);
}

TEST_CASE("Nothing is sent without encryption, except to this computer") {
    for (const char* url : {"http://example.com", "http://127.0.0.1.example.com", "http://127.0.0.1@example.com", "http://localhost:1@example.com", "http://localhost\\@example.com",
                            "file:///etc/hosts", "ftp://localhost", "", "https://a b", "https://a\nb"}) {
        CAPTURE(url);
        CHECK_FALSE(internet::IsAllowed({.url = url}));
        CHECK(Get({.url = url}).failure == Failure::NotAllowed);
    }
    CHECK(internet::IsAllowed({.url = "https://example.com/a"}));
    CHECK(internet::IsAllowed({.url = "http://localhost:80/a"}));
    CHECK_FALSE(internet::IsAllowed({.url = "https://example.com", .headers = {{"X-Key", "a\r\nX-Other: b"}}}));
    CHECK_FALSE(internet::IsAllowed({.url = "https://example.com", .headers = {{"X Key", "a"}}}));
}

TEST_CASE("A request can be cancelled, and is when nobody waits for it any more") {
    FakeServer server([](const auto&) { return FakeServer::Answer{.wait_ms = 3000}; });
    const auto start = std::chrono::steady_clock::now();
    auto call = internet::Send({.url = server.Address()});
    CHECK_FALSE(call.Poll());
    std::this_thread::sleep_for(30ms);
    call.Cancel();
    CHECK(WaitFor(call).failure == Failure::Cancelled);
    CHECK_FALSE(call.Poll());  // once
    {
        auto forgotten = internet::Send({.url = server.Address()});
        call = std::move(forgotten);
    }
    call.Cancel();
    CHECK(WaitFor(call).failure == Failure::Cancelled);
    { auto gone = internet::Send({.url = server.Address()}); }
    CHECK(std::chrono::steady_clock::now() - start < 2s);
}

TEST_CASE("The internet and the keys use no other part of Boron, and only one file each knows how") {
    const std::filesystem::path source = BORON_SOURCE;
    int files = 0;
    for (const auto* folder : {"internet", "security"}) {
        for (const auto& file : std::filesystem::recursive_directory_iterator(source / folder)) {
            if (!file.is_regular_file()) continue;
            std::ifstream in(file.path());
            CAPTURE(file.path().string());
            ++files;
            for (std::string line; std::getline(in, line);) {
                if (!line.starts_with("#include \"")) continue;
                CHECK_MESSAGE(line.starts_with("#include \"" + std::string(folder) + "/"), line);
            }
        }
    }
    CHECK(files >= 4);
    // Only the one file that is made for it.
    for (const auto* folder : {"agent", "core", "internet", "security", "studio", "trainer"}) {
        for (const auto& file : std::filesystem::recursive_directory_iterator(source / folder)) {
            if (!file.is_regular_file() || file.path().filename() == "client.cpp") continue;
            std::ifstream in(file.path());
            std::stringstream text;
            text << in.rdbuf();
            CHECK_MESSAGE(text.str().find("#include <curl/") == std::string::npos, file.path().string());
        }
    }
}
