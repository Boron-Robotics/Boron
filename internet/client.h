#pragma once

#include "internet/request.h"

#include <memory>
#include <optional>

namespace boron::internet {

// One request on its way. It runs in the background, and is cancelled when this is destroyed.
class Call {
public:
    Call(Call&&) noexcept = default;
    Call& operator=(Call&& other) noexcept;
    ~Call();

    // The answer, once, when it is there. It never waits, so it can be called every frame.
    std::optional<Reply> Poll();
    // The next Poll() then says Cancelled, unless the answer was already there.
    void Cancel();

private:
    struct State;
    explicit Call(std::shared_ptr<State> state) : state_(std::move(state)) {}
    friend Call Send(Request request);
    static void Run(const std::shared_ptr<State>& state);
    static Reply Fetch(State& state);

    std::shared_ptr<State> state_;
};

// Nothing is followed to another address, so what is in the headers only ever reaches the one that was asked.
Call Send(Request request);

}  // namespace boron::internet
