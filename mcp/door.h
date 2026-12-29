#pragma once

#include "agent/tool_runner.h"
#include "local_link/caller.h"
#include "local_link/host.h"
#include "mcp/server.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// The way from boron_mcp, which an app starts, into the Boron that is open. What goes through it is only the name of a
// tool with its inputs, and its answer.
namespace boron::mcp {

// Where both look for each other.
std::filesystem::path MeetingPlace();

// The side of boron_mcp.
class WayIn {
public:
    WayIn(std::filesystem::path place, std::string app) : caller_(std::move(place), std::move(app)) {}
    ToolReply Run(const agent::Tool& tool, const nlohmann::json& inputs);
    void Connect() { (void)caller_.Connect(); }  // so that Boron can show the app before it asks for anything

private:
    local_link::Caller caller_;
};

// The side of Boron. Open only while the user allows it.
class Door {
public:
    explicit Door(std::filesystem::path place = MeetingPlace()) : place_(std::move(place)) {}

    // Returns false when it cannot be opened. Closing ends every connection at once.
    bool Open(bool open);
    bool IsOpen() const noexcept { return host_ != nullptr; }
    std::vector<std::string> Apps() const;  // that are connected, each once

    // Runs what apps ask for. Call it every frame, where the project may change.
    using Run = std::function<ToolReply(const std::string& app, const agent::ToolCall& call)>;
    void Serve(const Run& run);

private:
    std::filesystem::path place_;
    std::unique_ptr<local_link::Host> host_;
};

}  // namespace boron::mcp
