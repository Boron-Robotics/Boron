#include "studio/agent/ai_agent.h"

#include "core/text.h"
#include "studio/agent/ai_connection.h"

#include <string_view>

namespace boron::studio {

using core::Word;

void AiAgent::Ask(const std::string& question, const AgentView& view) {
    std::string around;
    for (const auto& name : view.sees) around += (around.empty() ? "Open in Boron: " : ", ") + name;
    if (project_.IsTraining()) around += ". A training is running, so your changes will only be suggested.";
    loop_.Ask(question, around);
}

std::optional<AgentAnswer> AiAgent::Poll(float) {
    auto done = loop_.Poll();
    if (!done) return std::nullopt;
    if (done->problem) return AgentAnswer{ProblemText(done->problem, connector_.Current())};
    return book_->Keep(std::move(done->text), std::move(done->tools));
}

std::string AiAgent::Doing() const {
    const agent::Tool* tool = loop_.LastTool();
    if (!tool) return {};
    switch (tool->area) {
        case agent::ToolArea::Scene: return tool->changes ? Word("ai.doing.scene_change") : Word("ai.doing.scene_read");
        case agent::ToolArea::World: return Word("ai.doing.world_read");
        case agent::ToolArea::Settings: return tool->changes ? Word("ai.doing.settings_change") : Word("ai.doing.settings_read");
        case agent::ToolArea::Network: return tool->changes ? Word("ai.doing.network_change") : Word("ai.doing.network_read");
        case agent::ToolArea::Training: return Word("ai.doing.training_read");
        case agent::ToolArea::Help: return Word("ai.doing.help_read");
    }
    return {};
}

AgentIdentity AiAgent::Who() const {
    const auto* provider = connector_.Current();
    const auto* account = provider ? connector_.AccountOf(*provider) : nullptr;
    if (!account) return {};
    return {.name = provider->name, .company = provider->company, .model = account->model_name.empty() ? account->model : account->model_name};
}

}  // namespace boron::studio
