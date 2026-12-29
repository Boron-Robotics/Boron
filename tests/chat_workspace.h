#pragma once

#include "studio/agent/agent_view.h"
#include "studio/serializer.h"
#include "studio/workspace.h"
#include "tests/config_folder.h"
#include "tests/fake_ai.h"
#include "tests/ui_test_harness.h"

#include <doctest/doctest.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>

namespace boron::tests {

// Where the studio looks for an AI, for as long as this lives. The tests start with a place where there is none.
struct AiAddress {
    explicit AiAddress(const std::string& address) : old(std::getenv("BORON_AI_TEST_ADDRESS")) { Set(address); }
    ~AiAddress() { Set(old); }
    AiAddress(const AiAddress&) = delete;
    AiAddress& operator=(const AiAddress&) = delete;
    static void Set(const std::string& value) {
#if defined(_WIN32)
        _putenv_s("BORON_AI_TEST_ADDRESS", value.c_str());
#else
        setenv("BORON_AI_TEST_ADDRESS", value.c_str(), 1);
#endif
    }
    std::string old;
};

// The project window with a rocket, and an AI that is not one.
struct ChatWorkspace {
    std::filesystem::path dir = std::filesystem::temp_directory_path() / ("boron_chat_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    FakeAi ai;
    AiAddress address{ai.server.Address()};
    ConfigFolder settings{dir / "config"};
    HeadlessUiHarness ui{ImVec2(1440, 880)};
    studio::AppConfigManager config;
    std::unique_ptr<studio::StudioWorkspace> ws;

    explicit ChatWorkspace(bool connected = true) {
        ImGui::GetIO().ConfigMacOSXBehaviors = false;  // the same keys on every system
        core::ProjectData p;
        std::string err;
        REQUIRE(studio::CreateNewProjectOnDisk(dir / "p", "Test", core::ProjectTemplateKind::RocketLanding, 2, p, err));
        ws = std::make_unique<studio::StudioWorkspace>(std::move(p), config, core::GetBuildInfo());
        if (connected) REQUIRE(ConnectTo(config.Ai(), *agent::FindProvider("claude")));
        Frames(2);
    }
    ~ChatWorkspace() { std::error_code ec; std::filesystem::remove_all(dir, ec); }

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
    // Draws until the chat has its answer. `each` is called after every frame.
    bool UntilAnswered(const std::function<void()>& each = [] {}) {
        return Until([&] { Frames(1); each(); return !ws->Chat().Talk().Thinking(); });
    }
};

}  // namespace boron::tests
