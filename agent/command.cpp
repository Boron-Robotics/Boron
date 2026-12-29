#include "agent/command.h"

#include "core/text.h"

namespace boron::agent {

using core::Say;

namespace {

constexpr std::string_view kSpaces = " \t\r\n";

// Up to the next space or `end`, or all of what is in quotes. Returns false when a quote is not closed.
bool Take(std::string_view& rest, char end, std::string& out) {
    out.clear();
    bool quoted = false;
    size_t at = 0;
    for (; at < rest.size(); ++at) {
        const char c = rest[at];
        if (c == '"') quoted = !quoted;
        else if (!quoted && (c == end || kSpaces.find(c) != std::string_view::npos)) break;
        else out += c;
    }
    rest.remove_prefix(at);
    return !quoted;
}

void SkipSpaces(std::string_view& rest) { rest.remove_prefix(std::min(rest.find_first_not_of(kSpaces), rest.size())); }

}  // namespace

bool IsCommand(std::string_view text) {
    SkipSpaces(text);
    return text.size() > 1 && text[0] == '/' && ((text[1] >= 'a' && text[1] <= 'z') || (text[1] >= 'A' && text[1] <= 'Z'));
}

std::variant<ToolCall, std::string> ReadCommand(std::string_view text) {
    SkipSpaces(text);
    if (text.starts_with('/')) text.remove_prefix(1);
    ToolCall call;
    if (!Take(text, ' ', call.tool)) return Say("ai_tool.wrong.quote");
    for (SkipSpaces(text); !text.empty(); SkipSpaces(text)) {
        std::string name, value;
        if (!Take(text, '=', name)) return Say("ai_tool.wrong.quote");
        if (name.empty() || !text.starts_with('=')) return Say("ai_tool.wrong.command", {{"word", name}});
        text.remove_prefix(1);
        if (!Take(text, ' ', value)) return Say("ai_tool.wrong.quote");
        if (call.inputs.contains(name)) return Say("ai_tool.wrong.twice", {{"input", name}});
        call.inputs[name] = value;
    }
    return call;
}

ToolResult RunCommand(ToolRunner& runner, std::string_view text, std::span<const Tool> tools) {
    std::string_view rest = text;
    SkipSpaces(rest);
    std::string first;
    Take(rest, ' ', first);
    if (first == "/help") {
        SkipSpaces(rest);
        if (rest.starts_with('/')) rest.remove_prefix(1);
        std::string which;
        Take(rest, ' ', which);
        if (which.empty()) return Answer(HelpText(tools));
        const Tool* tool = FindTool(tools, which);
        return tool ? Answer(HelpText(*tool)) : Failed(Say("ai_tool.wrong.unknown", {{"tool", which}}));
    }
    auto call = ReadCommand(text);
    if (const auto* why = std::get_if<std::string>(&call)) return Failed(*why);
    return runner.Run(std::move(std::get<ToolCall>(call)));
}

}  // namespace boron::agent
