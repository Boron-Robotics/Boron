#pragma once

// What can be set from outside, mostly to try Boron out without touching the user's own things.
namespace boron::core::variables {

inline constexpr const char* kConfigFolder = "BORON_CONFIG_DIR";            // instead of the user's folder for settings
inline constexpr const char* kAiTestAddress = "BORON_AI_TEST_ADDRESS";      // instead of the addresses of the AI providers
inline constexpr const char* kSmokeProject = "BORON_SMOKE_PROJECT_DIR";     // where --smoke-test makes its project

}  // namespace boron::core::variables
