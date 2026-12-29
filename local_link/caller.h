#pragma once

#include "local_link/line.h"

#include <chrono>
#include <filesystem>
#include <string>

namespace boron::local_link {

// The side that calls. It does not matter which side starts first: it looks for a host again whenever there is none.
class Caller {
public:
    // Looks for the notes of hosts in `folder`. The name is how the host sees this one.
    Caller(std::filesystem::path folder, std::string name) : folder_(std::move(folder)), name_(std::move(name)) {}

    enum class State : uint8_t {
        Fine,
        NobodyThere,
        Several,    // hosts, and no way to tell which one is meant
        Lost,       // the host went away before it answered
        NoAnswer,   // in time. The host leaves it out if it did not start with it
    };
    // Does nothing when it is connected already.
    State Connect();
    struct Reply {
        State state = State::Fine;
        std::string text = {};
    };
    Reply Ask(std::string_view text, std::chrono::milliseconds wait);

private:
    std::filesystem::path folder_;
    std::string name_;
    Line line_;
};

}  // namespace boron::local_link
