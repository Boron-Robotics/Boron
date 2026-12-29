#include "agent/tool_list.h"
#include "mcp/door.h"
#include "mcp/server.h"

#include <condition_variable>
#include <deque>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#if defined(_WIN32)
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif

// boron_mcp: started by an app such as Claude or Antigravity, once for each. They talk over its input and output, a line for
// every message, and what it is asked to do happens in the Boron that is open. It ends when the app closes its input.
int main() {
#if defined(_WIN32)
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    std::mutex mutex;
    std::condition_variable arrived;
    std::deque<std::string> lines;
    bool ended = false;
    std::thread reading([&] {
        for (std::string line; std::getline(std::cin, line);) {
            const std::lock_guard lock(mutex);
            lines.push_back(std::move(line));
            arrived.notify_one();
        }
        const std::lock_guard lock(mutex);
        ended = true;
        arrived.notify_one();
    });

    std::optional<boron::mcp::WayIn> way;
    boron::mcp::Server server(boron::agent::AllTools(), [&](const boron::agent::Tool& tool, const nlohmann::json& inputs) {
        if (!way) way.emplace(boron::mcp::MeetingPlace(), server.App());
        return way->Run(tool, inputs);
    });
    while (true) {
        std::optional<std::string> line;
        {
            std::unique_lock lock(mutex);
            arrived.wait_for(lock, std::chrono::seconds(2), [&] { return ended || !lines.empty(); });
            if (!lines.empty()) {
                line = std::move(lines.front());
                lines.pop_front();
            } else if (ended) {
                break;
            }
        }
        if (line) {
            if (const auto answer = server.Answer(*line)) std::cout << *answer << "\n" << std::flush;
        }
        // Boron may be opened later, or its switch turned on.
        if (!way && !server.App().empty()) way.emplace(boron::mcp::MeetingPlace(), server.App());
        if (way) way->Connect();
    }
    reading.join();
    return 0;
}
