#pragma once

#include "agent/tool.h"

#include <functional>
#include <optional>
#include <span>
#include <string>

// MCP (Model Context Protocol) is how apps such as Claude or Antigravity use the tools of other programs. This folder
// speaks it, and knows nothing about keys or companies.
namespace boron::mcp {

struct ToolReply {
    bool ok = true;
    std::string text = {};
};

// Turns the messages of an app into calls of tools. Reads and writes nothing itself.
class Server {
public:
    using RunTool = std::function<ToolReply(const agent::Tool& tool, const nlohmann::json& inputs)>;
    Server(std::span<const agent::Tool> tools, RunTool run) : tools_(tools), run_(std::move(run)) {}

    // The answer to one line, also a line. Nothing when it needs none.
    std::optional<std::string> Answer(const std::string& line);
    // The name of the app, as people write it: "Claude Code". Empty until it has said it.
    const std::string& App() const noexcept { return app_; }

private:
    std::optional<nlohmann::json> AnswerOne(const nlohmann::json& message);
    nlohmann::json Welcome(const nlohmann::json& params);
    nlohmann::json List() const;
    nlohmann::json Call(const nlohmann::json& params) const;

    std::span<const agent::Tool> tools_;
    RunTool run_;
    std::string app_;
};

}  // namespace boron::mcp
