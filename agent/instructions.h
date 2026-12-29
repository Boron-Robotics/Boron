#pragma once

#include <cstdint>
#include <string>

namespace boron::agent {

// What every AI is told before the conversation starts. It has to stay the same during one, or providers would not accept
// what was said before, so whatever changes goes along with the question.
enum class Where : uint8_t { Chat, OtherApp };  // it answers
std::string Instructions(Where where);

}  // namespace boron::agent
