#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// A private line between two programs of one user on one computer. Knows nothing about what they say, and uses no other
// part of Boron.
namespace boron::local_link {

// The side that is called. It listens in the background and collects what it is asked, to be answered whenever it suits.
class Host {
public:
    // Null when it does not work. Leaves a note in `folder`, which callers look for.
    static std::unique_ptr<Host> Open(const std::filesystem::path& folder);
    ~Host();  // ends every connection at once
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

    struct Request {
        uint64_t id = 0;
        std::string from;  // the name the caller gave itself
        std::string text;
    };
    // The oldest that nobody took yet, without waiting. Those of a caller who gave up are left out.
    std::optional<Request> Next();
    void Answer(uint64_t id, std::string text);

    // The names of who is connected right now.
    std::vector<std::string> Connected() const;

private:
    struct State;
    Host();
    std::unique_ptr<State> s_;
};

}  // namespace boron::local_link
