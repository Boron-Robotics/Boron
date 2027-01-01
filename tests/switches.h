#pragma once

#include <cstdlib>

namespace boron::tests {

// What the computer that runs the tests asks for, as an environment variable that is not empty:
//   BORON_TEST_DOWNLOAD     sets up Boron's own Python for real, which downloads about 200 MB
//   BORON_TEST_NO_TRAINING  leaves out the tests that train a robot, which take minutes
inline bool Asked(const char* name) {
    const char* text = std::getenv(name);
    return text && text[0];
}

}  // namespace boron::tests
