#include "core/training_text.h"

#include "core/text.h"

#include <cstdio>

namespace boron::core {

const char* StateText(TrainingState state) {
    switch (state) {
        case TrainingState::Starting: return Word("training.state.starting");
        case TrainingState::Running: return Word("card.training");
        case TrainingState::Paused: return Word("training.state.paused");
        case TrainingState::Stopped: return Word("training.state.stopped");
        case TrainingState::TimeUp: return Word("training.state.time_up");
        case TrainingState::Failed: return Word("training.state.failed");
        case TrainingState::Interrupted: break;
    }
    return Word("training.state.interrupted");
}

std::string TimeText(double seconds) {
    const auto s = static_cast<long long>(seconds);
    if (s >= 3600) return Say("time.hours", {{"hours", s / 3600}, {"minutes", s / 60 % 60}});
    if (s >= 60) return Say("time.minutes", {{"minutes", s / 60}, {"seconds", s % 60}});
    return Say("time.seconds", {{"seconds", s}});
}

std::string ScoreText(double score) {
    char text[48];
    std::snprintf(text, sizeof(text), "%+.1f", score);
    return std::string(text) == "-0.0" || std::string(text) == "+0.0" ? "0.0" : text;
}

std::string GoalsText(double share) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.0f %%", 100 * share);
    return text;
}

}  // namespace boron::core
