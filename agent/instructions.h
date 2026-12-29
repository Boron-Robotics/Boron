#pragma once

#include <string>

namespace boron::agent {

// What every AI is told before the conversation starts. It has to stay the same during one, or providers would not accept
// what was said before, so whatever changes goes along with the question.
std::string Instructions();

}  // namespace boron::agent
