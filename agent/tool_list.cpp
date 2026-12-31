#include "agent/tool_list.h"

#include "agent/tools/areas.h"
#include "core/text.h"

#include <optional>

namespace boron::agent {

using core::Say;
using core::Word;

std::span<const Tool> AllTools() {
    static const std::vector<Tool> all = [] {
        std::vector<Tool> out;
        // One line for each area.
        for (const auto area : {SceneTools(), WorldTools(), SettingsTools(), NetworkTools(), TrainingTools(), HelpTools()}) out.insert(out.end(), area.begin(), area.end());
        return out;
    }();
    return all;
}

const Tool* FindTool(std::span<const Tool> tools, std::string_view full_name) {
    for (const Tool& tool : tools) if (tool.FullName() == full_name) return &tool;
    return nullptr;
}

std::string HelpText(std::span<const Tool> tools) {
    std::string out = Word("ai_tool.help.start");
    std::optional<ToolArea> area;
    for (const Tool& tool : tools) {
        if (area != tool.area) {
            area = tool.area;
            std::string title = core::NameOf(tool.area);
            if (title[0] >= 'a' && title[0] <= 'z') title[0] = static_cast<char>(title[0] - 'a' + 'A');
            out += "\n\n# " + title;
        }
        out += "\n- `/" + tool.FullName();
        for (const auto& input : tool.inputs) if (input.needed) out += std::string(" ") + input.name + "=";
        out += "` " + std::string(Word(tool.about));
    }
    return out + "\n\n" + Word("ai_tool.help.end");
}

std::string HelpText(const Tool& tool) {
    std::string out = "# " + tool.FullName() + "\n" + Word(tool.about);
    for (const auto& input : tool.inputs) {
        out += "\n- `" + std::string(input.name) + "` " + Word(input.about);
        if (!input.needed) out += std::string(" ") + Word("ai_tool.help.optional");
        if (input.choices) out += " " + Say("ai_tool.help.one_of", {{"choices", Join(input.choices())}});
    }
    return out;
}

}  // namespace boron::agent
