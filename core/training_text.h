#pragma once

#include "core/training.h"

#include <string>

// How trainings are described, the same everywhere.
namespace boron::core {

const char* StateText(TrainingState state);        // "Paused"
std::string TimeText(double seconds);              // "2 h 5 min"
std::string ScoreText(double score);               // "+26.1"
std::string GoalsText(double share);               // "40 %"

}  // namespace boron::core
