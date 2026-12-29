#pragma once

#include "local_link/system.h"

#include <chrono>
#include <optional>
#include <string>
#include <string_view>

namespace boron::local_link {

// Whole texts over a socket, one after the other.
class Line {
public:
    static constexpr size_t kLongest = 64u << 20;

    explicit Line(Socket socket = {}) : socket_(std::move(socket)) {}
    explicit operator bool() const noexcept { return static_cast<bool>(socket_); }
    void Close() noexcept { socket_.Close(), arrived_.clear(); }

    // False, and closed, when the other side is gone.
    bool Send(std::string_view text);
    // The next text, or nothing when none is complete by then. Closed when the other side is gone or sends more than `longest`.
    std::optional<std::string> Receive(std::chrono::milliseconds wait, size_t longest = kLongest);

private:
    Socket socket_;
    std::string arrived_;
};

}  // namespace boron::local_link
