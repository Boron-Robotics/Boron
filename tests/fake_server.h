#pragma once

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace boron::tests {

// A web server on this computer, so that no test ever needs the internet.
class FakeServer {
public:
    struct Asked {
        std::string method, path, body;
        std::map<std::string, std::string> headers;  // names in lower case
    };
    struct Answer {
        int status = 200;
        std::string body = "{}";
        std::vector<std::string> headers = {};
        int wait_ms = 0;
        bool hang_up = false;  // without an answer
    };
    explicit FakeServer(std::function<Answer(const Asked&)> answer);
    ~FakeServer();
    FakeServer(const FakeServer&) = delete;
    FakeServer& operator=(const FakeServer&) = delete;

    std::string Address() const;       // http://127.0.0.1:12345
    std::vector<Asked> All() const;    // that came in so far

private:
    struct State;
    std::shared_ptr<State> state_;
};

}  // namespace boron::tests
