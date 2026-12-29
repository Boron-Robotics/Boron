#include "tests/fake_server.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <stdexcept>
#include <thread>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
using Socket = SOCKET;
static void Close(Socket s) { closesocket(s); }
#else
#include <arpa/inet.h>
#include <csignal>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using Socket = int;
static void Close(Socket s) { close(s); }
#endif

namespace boron::tests {

struct FakeServer::State {
    std::function<Answer(const Asked&)> answer;
    Socket listener{};
    int port = 0;
    std::atomic<bool> over = false;
    mutable std::mutex lock;
    std::vector<Asked> all;
    std::thread thread;

    // Whether there is something to read, within a short time.
    static bool Ready(Socket s) {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(s, &set);
        timeval wait{0, 20'000};
        return select(static_cast<int>(s) + 1, &set, nullptr, nullptr, &wait) > 0;
    }

    bool Read(Socket s, Asked& asked) {
        std::string text;
        size_t end = std::string::npos, length = 0;
        while (!over) {
            if (end == std::string::npos && (end = text.find("\r\n\r\n")) != std::string::npos) {
                size_t at = text.find("\r\n");
                const std::string first = text.substr(0, at);
                asked.method = first.substr(0, first.find(' '));
                asked.path = first.substr(asked.method.size() + 1, first.rfind(' ') - asked.method.size() - 1);
                while (at < end) {
                    const size_t from = at + 2, to = text.find("\r\n", from), colon = text.find(':', from);
                    std::string name = text.substr(from, colon - from);
                    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                    asked.headers[name] = text.substr(colon + 2, to - colon - 2);
                    at = to;
                }
                if (asked.headers.count("content-length")) length = std::stoul(asked.headers["content-length"]);
            }
            if (end != std::string::npos && text.size() >= end + 4 + length) {
                asked.body = text.substr(end + 4, length);
                return true;
            }
            if (!Ready(s)) continue;
            char part[4096];
            const auto n = recv(s, part, sizeof(part), 0);
            if (n <= 0) return false;
            text.append(part, static_cast<size_t>(n));
            if (text[0] == 0x16) return false;  // encrypted, which it cannot do
        }
        return false;
    }

    void Serve(Socket s) {
        Asked asked;
        if (Read(s, asked)) {
            const Answer a = answer(asked);
            {
                const std::scoped_lock hold(lock);
                all.push_back(asked);
            }
            for (int waited = 0; waited < a.wait_ms && !over; waited += 10) std::this_thread::sleep_for(std::chrono::milliseconds(10));
            if (!a.hang_up) {
                std::string out = "HTTP/1.1 " + std::to_string(a.status) + " X\r\nContent-Length: " + std::to_string(a.body.size()) + "\r\nConnection: close\r\n";
                for (const auto& h : a.headers) out += h + "\r\n";
                out += "\r\n" + a.body;
                for (size_t sent = 0; sent < out.size();) {
                    const auto n = send(s, out.data() + sent, static_cast<int>(out.size() - sent), 0);
                    if (n <= 0) break;
                    sent += static_cast<size_t>(n);
                }
            }
        }
        Close(s);
    }

    void Run() {
        std::vector<std::thread> open;  // several at once
        while (!over) {
            if (!Ready(listener)) continue;
            const Socket s = accept(listener, nullptr, nullptr);
            open.emplace_back([this, s] { Serve(s); });
        }
        for (auto& t : open) t.join();
    }
};

FakeServer::FakeServer(std::function<Answer(const Asked&)> answer) : state_(std::make_shared<State>()) {
#if defined(_WIN32)
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
#else
    std::signal(SIGPIPE, SIG_IGN);  // when the other side is gone
#endif
    state_->answer = std::move(answer);
    state_->listener = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in at{};
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t size = sizeof(at);
    if (bind(state_->listener, reinterpret_cast<sockaddr*>(&at), size) != 0 || listen(state_->listener, 16) != 0) throw std::runtime_error("no fake server");
    getsockname(state_->listener, reinterpret_cast<sockaddr*>(&at), &size);
    state_->port = ntohs(at.sin_port);
    state_->thread = std::thread([s = state_.get()] { s->Run(); });
}

FakeServer::~FakeServer() {
    state_->over = true;
    state_->thread.join();
    Close(state_->listener);
}

std::string FakeServer::Address() const { return "http://127.0.0.1:" + std::to_string(state_->port); }

std::vector<FakeServer::Asked> FakeServer::All() const {
    const std::scoped_lock hold(state_->lock);
    return state_->all;
}

}  // namespace boron::tests
