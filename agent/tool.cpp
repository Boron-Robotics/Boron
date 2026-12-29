#include "agent/tool.h"

#include "core/numbers.h"
#include "core/settings/names.h"
#include "core/settings/setting.h"
#include "core/text.h"

#include <algorithm>

namespace boron::agent {

using core::Say;
using nlohmann::json;

std::string Inputs::Text(std::string_view name) const {
    const auto it = values_.find(name);
    return it == values_.end() ? std::string() : it->get<std::string>();
}

std::optional<float> Inputs::Number(std::string_view name) const {
    const auto it = values_.find(name);
    return it == values_.end() ? std::nullopt : std::optional(it->get<float>());
}

std::optional<core::Vec3> Inputs::Point(std::string_view name) const {
    const auto it = values_.find(name);
    return it == values_.end() ? std::nullopt : std::optional(it->get<core::Vec3>());
}

std::string Join(std::span<const std::string> names) {
    std::string out;
    for (const auto& name : names) out += (out.empty() ? "" : ", ") + name;
    return out;
}

namespace {

std::string CheckInput(const ToolInput& input, json& value) {
    switch (input.kind) {
        case InputKind::Text: {
            if (value.is_number()) value = core::FormatNumber(value.get<double>());
            if (!value.is_string()) return Say("ai_tool.wrong.text", {{"input", input.name}});
            if (!input.choices) return {};
            const auto choices = input.choices();
            const auto it = std::find_if(choices.begin(), choices.end(), [&](const auto& c) { return core::SameName(c, value.get<std::string>()); });
            if (it == choices.end()) return Say("ai_tool.wrong.choice", {{"input", input.name}, {"value", value.get<std::string>()}, {"choices", Join(choices)}});
            value = *it;
            return {};
        }
        case InputKind::Number: {
            const auto number = core::ReadNumber(value);
            if (!number) return Say("ai_tool.wrong.number", {{"input", input.name}});
            value = *number;
            return {};
        }
        case InputKind::Point: {
            const auto point = core::ReadPoint(value);
            if (!point) return Say("ai_tool.wrong.point", {{"input", input.name}});
            value = *point;
            return {};
        }
        case InputKind::Value: break;
    }
    return {};
}

}  // namespace

std::string CheckInputs(const Tool& tool, json& values) {
    if (values.is_null()) values = json::object();
    if (!values.is_object()) return Say("ai_tool.wrong.inputs");
    std::vector<std::string> known;
    for (const auto& input : tool.inputs) known.emplace_back(input.name);
    std::erase_if(values.get_ref<json::object_t&>(), [](const auto& v) { return v.second.is_null(); });
    for (const auto& [name, value] : values.items()) {
        if (std::find(known.begin(), known.end(), name) != known.end()) continue;
        if (known.empty()) return Say("ai_tool.wrong.no_inputs", {{"tool", tool.FullName()}});
        return Say("ai_tool.wrong.unknown_input", {{"tool", tool.FullName()}, {"input", name}, {"inputs", Join(known)}});
    }
    for (const auto& input : tool.inputs) {
        const auto it = values.find(input.name);
        if (it == values.end()) {
            if (input.needed) return Say("ai_tool.wrong.missing", {{"tool", tool.FullName()}, {"input", input.name}, {"about", core::Word(input.about)}});
        } else if (std::string why = CheckInput(input, *it); !why.empty()) {
            return why;
        }
    }
    return {};
}

}  // namespace boron::agent
