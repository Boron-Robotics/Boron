#pragma once

#include "core/saved_names.h"
#include "agent/project_access.h"

#include <cstdint>
#include <nlohmann/json.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Everything an AI can do in Boron is a tool: a name, the inputs it needs and one function. A tool knows nothing of who
// calls it, and never sees the user interface.
//
// To add one: write its function in the file of its area in agent/tools/ and add it to the list at the end of that file.
namespace boron::agent {

enum class InputKind : uint8_t {
    Text,
    Number,
    Point,  // three numbers
    Value,  // whatever fits what it is for: a number, "on", a name
};

struct ToolInput {
    const char* name;
    const char* about;  // the key of its text
    InputKind kind = InputKind::Text;
    bool needed = true;
    std::vector<std::string> (*choices)() = nullptr;  // of a Text: nothing else is accepted
};

// What a call was given, after it was checked.
class Inputs {
public:
    explicit Inputs(nlohmann::json values) : values_(std::move(values)) {}
    bool Has(std::string_view name) const { return values_.contains(name); }
    std::string Text(std::string_view name) const;  // empty when it was not given
    std::optional<float> Number(std::string_view name) const;
    std::optional<core::Vec3> Point(std::string_view name) const;
    const nlohmann::json& Value(std::string_view name) const { return values_.at(std::string(name)); }

private:
    nlohmann::json values_;
};

struct ToolResult {
    bool ok = true;
    std::string text;    // the answer, or what was wrong and how to do it right. In simple formatting, see rich_text.h
    std::string change;  // what is different in the project now, in a few words

    // Both, for an AI.
    std::string Said() const { return change.empty() ? text : text.empty() ? change : change + (text.starts_with("- ") ? "\n" : ". ") + text; }
};
inline ToolResult Answer(std::string text) { return {.text = std::move(text)}; }
inline ToolResult Changed(std::string change, std::string text = {}) { return {.text = std::move(text), .change = std::move(change)}; }
inline ToolResult Failed(std::string why) { return {.ok = false, .text = std::move(why)}; }

struct Workplace {
    core::ProjectData& project;  // a copy: it only counts when the tool succeeds
    ProjectAccess& around;
};

// What a tool is about. Its name is the first half of the names of its tools, so it never changes.
enum class ToolArea : uint8_t { Scene, World, Settings, Network, Training, Help };
inline constexpr core::SavedName<ToolArea> kToolAreaNames[] = {
    {ToolArea::Scene, "scene"}, {ToolArea::World, "world"}, {ToolArea::Settings, "settings"},
    {ToolArea::Network, "network"}, {ToolArea::Training, "training"}, {ToolArea::Help, "help"}};
constexpr std::span<const core::SavedName<ToolArea>> NamesOf(ToolArea) { return kToolAreaNames; }

struct Tool {
    // Two names, because not every AI allows the same character between them.
    ToolArea area;
    const char* name;
    const char* about;  // the key of its text
    std::span<const ToolInput> inputs;
    bool changes;       // whether it changes the project
    ToolResult (*run)(const Workplace& at, const Inputs& in);

    std::string FullName() const { return std::string(core::NameOf(area)) + "." + name; }
};

// Turns what was sent into what the tool expects: "3" into 3, "1, 2, 3" into a point, a choice into how it is written.
// Returns what is wrong with it, or nothing.
std::string CheckInputs(const Tool& tool, nlohmann::json& values);

// "a, b, c"
std::string Join(std::span<const std::string> names);

}  // namespace boron::agent
