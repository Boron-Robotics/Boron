#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// What goes out to the internet and what comes back. This folder knows nothing about who asks, and uses no other part
// of Boron, so anything can use it.
namespace boron::internet {

struct Header {
    std::string name, value;
};
using Headers = std::vector<Header>;

struct Request {
    std::string url;                 // https only, or http to this computer
    Headers headers = {};
    std::string body = {};           // with one it is a POST, without one a GET
    std::chrono::milliseconds connect_within{15'000}, answer_within{60'000};
    size_t max_bytes = 32u << 20;    // of the answer
};

// Why there is no answer. An answer that says no, such as 404, is an answer: only who asked knows what it means.
enum class Failure : uint8_t {
    None,
    NotAllowed,    // never sent: the address is not encrypted, or something in the request is broken
    NoConnection,
    TimedOut,
    NotSecure,     // the other side could not prove who it is
    TooLarge,
    Cancelled,
};

struct Reply {
    Failure failure = Failure::None;
    int status = 0;                  // of HTTP, 0 without an answer
    Headers headers = {};
    std::string body = {};

    bool Ok() const noexcept { return failure == Failure::None && status >= 200 && status < 300; }
    // Upper and lower case are the same. Empty when it is not there.
    std::string_view HeaderValue(std::string_view name) const;
};

// Whether Send() would send it.
bool IsAllowed(const Request& request);

}  // namespace boron::internet
