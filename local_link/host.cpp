#include "local_link/host.h"

#include "local_link/line.h"
#include "local_link/note.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <list>
#include <map>
#include <mutex>
#include <thread>

namespace boron::local_link {

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {
constexpr auto kLook = 100ms;  // how often a waiting thread looks whether it should end
constexpr size_t kMostCallers = 16, kLongestHello = 1000;

bool Same(std::string_view a, std::string_view b) {  // takes as long wherever they differ
    unsigned different = a.size() != b.size();
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) different |= static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]);
    return !different;
}
}  // namespace

struct Host::State {
    Socket listener;
    fs::path note, socket;
    std::string secret;
    std::atomic<bool> stopping = false;

    mutable std::mutex mutex;  // for all below
    std::condition_variable answered;
    std::deque<Request> waiting;
    std::map<uint64_t, std::optional<std::string>> open;  // the answers of those that are not finished
    std::map<uint64_t, std::string> callers;
    uint64_t last = 0;

    struct Thread {
        std::atomic<bool> done = false;
        std::thread thread;
    };
    std::list<Thread> threads;  // only used by `listening`
    std::thread listening;

    void Listen() {
        while (!stopping) {
            Socket next = listener.Accept(static_cast<int>(kLook.count()));
            for (auto it = threads.begin(); it != threads.end();) {
                if (!it->done) {
                    ++it;
                    continue;
                }
                it->thread.join();
                it = threads.erase(it);
            }
            if (!next || threads.size() >= kMostCallers) continue;
            Thread& t = threads.emplace_back();
            t.thread = std::thread([this, &t, line = Line(std::move(next))]() mutable {
                Serve(line);
                line.Close();
                t.done = true;
            });
        }
        for (auto& t : threads) t.thread.join();
    }

    void Serve(Line& line) {
        // First the secret and a name.
        std::optional<std::string> hello;
        for (int i = 0; i < 50 && !hello && line && !stopping; ++i) hello = line.Receive(kLook, kLongestHello);
        if (!hello) return;
        const size_t end = hello->find('\n');
        if (end == std::string::npos || !Same(std::string_view(*hello).substr(0, end), secret) || !line.Send("welcome")) return;
        const std::string name = hello->substr(end + 1);
        uint64_t caller;
        {
            const std::lock_guard lock(mutex);
            callers[caller = ++last] = name;
        }
        while (!stopping && line) {
            if (auto text = line.Receive(kLook)) Ask(line, name, std::move(*text));
        }
        const std::lock_guard lock(mutex);
        callers.erase(caller);
    }

    void Ask(Line& line, const std::string& name, std::string text) {
        std::unique_lock lock(mutex);
        const uint64_t id = ++last;
        waiting.push_back({id, name, std::move(text)});
        open[id];
        std::optional<std::string> answer;
        while (!stopping && line && !answered.wait_for(lock, kLook, [&] { return stopping || open[id].has_value(); })) {
            // Nobody asks twice at once, so anything that arrives now means that the caller is gone.
            lock.unlock();
            (void)line.Receive(0ms);
            lock.lock();
        }
        answer = std::move(open[id]);
        open.erase(id);
        std::erase_if(waiting, [&](const Request& r) { return r.id == id; });
        lock.unlock();
        if (answer) line.Send(*answer);
    }
};

Host::Host() : s_(std::make_unique<State>()) {}

std::unique_ptr<Host> Host::Open(const fs::path& folder) {
    if (!MakePrivateFolder(folder)) return nullptr;
    std::error_code ec;
    // Left behind by a crash.
    for (const auto& old : NotesIn(folder)) {
        if (Socket::Connect(old.note.socket)) continue;
        fs::remove(old.file, ec);
        fs::remove(old.note.socket, ec);
    }
    std::unique_ptr<Host> out(new Host);
    State& s = *out->s_;
    const std::string name = RandomText(6);
    fs::path socket = folder / (name + ".sock");
    if (socket.u8string().size() > kLongestSocketPath) {
        // Folders of the system for passing things are short, and the secret protects it there as well.
        socket = fs::temp_directory_path(ec) / ("boron-" + name + ".sock");
    }
    s.secret = RandomText(32);
    s.listener = Socket::Listen(socket);
    if (!s.listener) return nullptr;
    s.socket = socket;
    s.note = folder / (name + ".note");
    if (!WriteNote(s.note, {s.socket, s.secret})) return nullptr;
    s.listening = std::thread([&s] { s.Listen(); });
    return out;
}

Host::~Host() {
    std::error_code ec;
    if (!s_->note.empty()) fs::remove(s_->note, ec);
    if (!s_->socket.empty()) fs::remove(s_->socket, ec);
    {
        const std::lock_guard lock(s_->mutex);
        s_->stopping = true;
    }
    s_->answered.notify_all();
    if (s_->listening.joinable()) s_->listening.join();
}

std::optional<Host::Request> Host::Next() {
    const std::lock_guard lock(s_->mutex);
    if (s_->waiting.empty()) return std::nullopt;
    Request out = std::move(s_->waiting.front());
    s_->waiting.pop_front();
    return out;
}

void Host::Answer(uint64_t id, std::string text) {
    {
        const std::lock_guard lock(s_->mutex);
        const auto it = s_->open.find(id);
        if (it == s_->open.end()) return;  // the caller gave up
        it->second = std::move(text);
    }
    s_->answered.notify_all();
}

std::vector<std::string> Host::Connected() const {
    const std::lock_guard lock(s_->mutex);
    std::vector<std::string> out;
    for (const auto& [id, name] : s_->callers) out.push_back(name);
    return out;
}

}  // namespace boron::local_link
