#include "studio/agent/sample_agent.h"

#include "core/text.h"

#include <utility>

namespace boron::studio {

using core::Word;

void SampleAgent::Ask(const std::string&, const AgentView& view) {
    using State = AgentChanges::State;
    left_ = kThinks;
    switch (view.screen) {
        case AgentScreen::Scene:
            waiting_ = {Word("ai.sample.scene"), {.texts = {Word("ai.sample.scene_change"), Word("ai.sample.scene_second")}}};
            break;
        case AgentScreen::Blueprint: waiting_ = {Word("ai.sample.blueprint"), {.texts = {Word("ai.sample.blueprint_change")}}}; break;
        case AgentScreen::Preview: waiting_ = {Word("ai.sample.preview")}; break;
        case AgentScreen::Train: waiting_ = {Word("ai.sample.train"), {.texts = {Word("ai.sample.train_change")}, .state = State::Suggested}}; break;
    }
}

std::optional<AgentAnswer> SampleAgent::Poll(float seconds) {
    if (!waiting_ || (left_ -= seconds) > 0) return std::nullopt;
    return std::exchange(waiting_, std::nullopt);
}

}  // namespace boron::studio
