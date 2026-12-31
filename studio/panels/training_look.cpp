#include "studio/panels/training_look.h"

#include "core/text.h"

#include <cstdio>

namespace boron::studio {

using namespace ui;
using core::tr;
using core::TrainingCommand;
using core::TrainingState;

StateLook LookOf(TrainingState state) {
    const auto tone = [&] {
        switch (state) {
            case TrainingState::Starting: return ChipTone::Blue;
            case TrainingState::Running: return ChipTone::Green;
            case TrainingState::Paused: case TrainingState::Interrupted: return ChipTone::Amber;
            case TrainingState::Stopped: case TrainingState::TimeUp: return ChipTone::Neutral;
            case TrainingState::Failed: break;
        }
        return ChipTone::Red;
    };
    return {core::StateText(state), tone()};
}

std::string TrainingLabel(TrainingState state) {
    if (state == TrainingState::Running) return tr("card.training");
    if (state == TrainingState::TimeUp) return tr("training.state.finished");
    return tr("training.state.title", {{"state", LookOf(state).text}});
}

void TrainingNumbers(const core::TrainingStatus& s) {
    PropertyValue(tr("training.time"), TimeText(s.active_seconds));
    PropertyValue(tr("training.episodes"), GroupedNumber(static_cast<int64_t>(s.episodes)));
    PropertyValue(tr("field.average_score"), s.episodes ? ScoreText(s.recent_score) : "-");
    PropertyValue(tr("field.reached_goal"), s.episodes ? GoalsText(s.recent_goals) : "-");
    if (s.has_best) PropertyValue(tr("training.best_saved"), ScoreText(s.best_score), tokens::Success);
}

void SpeedRow(const core::TrainingStatus& s) {
    if (s.state > TrainingState::Paused) return;
    if (s.state != TrainingState::Running) return PropertyValue(tr("field.speed"), "-");  // so that the buttons below stay in place
    char text[48];
    std::snprintf(text, sizeof(text), "%.0f", s.times_real_time);
    PropertyValue(tr("field.speed"), tr("common.real_time", {{"times", text}}));
}

std::optional<TrainingCommand> TrainingButtons(TrainingState state, std::optional<TrainingCommand> asked, ButtonSize size) {
    std::optional<TrainingCommand> clicked;
    const bool stopping = asked == TrainingCommand::Stop;
    // As wide as the longest text each one can have, so that they stay in place while they change.
    const auto widest = [&](std::initializer_list<const char*> texts) {
        float width = 0;
        for (const char* text : texts) width = std::max(width, ui::ButtonWidth(text, size));
        return width;
    };
    const float first = widest({tr("common.pause"), tr("training.pausing"), tr("training.resume")});
    const float second = widest({tr("training.stop"), tr("training.saving")});
    ControlRow("##training_actions", {
        [&] {
            if (state == TrainingState::Paused) {
                if (Button(tr("training.resume"), {.variant = ButtonVariant::Primary, .size = size, .disabled = asked.has_value(), .width = first})) clicked = TrainingCommand::Run;
            } else if (Button(asked == TrainingCommand::Pause ? tr("training.pausing") : tr("common.pause"),
                              {.size = size, .disabled = asked.has_value() || state == TrainingState::Starting, .width = first})) {
                clicked = TrainingCommand::Pause;
            }
        },
        [&] {
            if (Button(stopping ? tr("training.saving") : tr("training.stop"), {.variant = ButtonVariant::Danger, .size = size, .disabled = stopping, .width = second,
                                                         .tooltip = tr("training.stop_tip")})) clicked = TrainingCommand::Stop;
        }});
    return clicked;
}

bool HasDone(TrainingCommand asked, TrainingState state) {
    return state > TrainingState::Paused || (asked == TrainingCommand::Pause && state == TrainingState::Paused) ||
           (asked == TrainingCommand::Run && state == TrainingState::Running);
}

}  // namespace boron::studio
