#include "internet/client.h"

#include <curl/curl.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <thread>
#include <utility>

// The only file that uses libcurl.
namespace boron::internet {

struct Call::State {
    Request request;
    std::atomic<bool> cancelled = false;
    std::mutex lock;                // for what is below
    std::optional<Reply> reply;
    CURLM* waiting = nullptr;       // to wake it up when it is cancelled
};

namespace {

// So that the program does not end in the middle of a request. Never destroyed, because the last thread may still use it.
struct Running {
    std::mutex lock;
    std::condition_variable less;
    int count = 0;
};
Running& AllRunning() {
    static Running* all = [] {
        auto* made = new Running;
        curl_global_init(CURL_GLOBAL_DEFAULT);
        std::atexit([] {
            auto& r = AllRunning();
            std::unique_lock hold(r.lock);
            r.less.wait_for(hold, std::chrono::seconds(2), [&] { return r.count == 0; });
        });
        return made;
    }();
    return *all;
}

struct Received {
    Reply reply;
    size_t max_bytes;
    bool too_large = false;
};

size_t TakeBody(char* data, size_t, size_t size, void* to) {
    auto& got = *static_cast<Received*>(to);
    if (got.reply.body.size() + size > got.max_bytes) {
        got.too_large = true;
        return 0;  // ends it
    }
    got.reply.body.append(data, size);
    return size;
}

size_t TakeHeader(char* data, size_t, size_t size, void* to) {
    std::string_view line(data, size);
    auto& headers = static_cast<Received*>(to)->reply.headers;
    if (line.starts_with("HTTP/")) headers.clear();  // those before were of a "100 Continue"
    if (const size_t colon = line.find(':'); colon != std::string_view::npos && headers.size() < 200) {
        const auto trimmed = [](std::string_view s) {
            const size_t from = s.find_first_not_of(" \t\r\n"), end = s.find_last_not_of(" \t\r\n");
            return from == std::string_view::npos ? std::string() : std::string(s.substr(from, end - from + 1));
        };
        headers.push_back({std::string(line.substr(0, colon)), trimmed(line.substr(colon + 1))});
    }
    return size;
}

Failure MeaningOf(CURLcode code) {
    switch (code) {
        case CURLE_OK: return Failure::None;
        case CURLE_OPERATION_TIMEDOUT: return Failure::TimedOut;
        case CURLE_UNSUPPORTED_PROTOCOL:
        case CURLE_URL_MALFORMAT: return Failure::NotAllowed;
        case CURLE_SSL_CONNECT_ERROR:
        case CURLE_PEER_FAILED_VERIFICATION:
        case CURLE_SSL_CERTPROBLEM:
        case CURLE_SSL_CIPHER:
        case CURLE_SSL_CACERT_BADFILE:
        case CURLE_SSL_ISSUER_ERROR: return Failure::NotSecure;
        default: return Failure::NoConnection;
    }
}

struct EndEasy { void operator()(CURL* c) const { curl_easy_cleanup(c); } };
struct EndList { void operator()(curl_slist* l) const { curl_slist_free_all(l); } };

}  // namespace

Reply Call::Fetch(State& state) {
    const Request& ask = state.request;
    const std::unique_ptr<CURL, EndEasy> easy(curl_easy_init());
    CURLM* multi = curl_multi_init();
    if (!easy || !multi) {
        if (multi) curl_multi_cleanup(multi);
        return {.failure = Failure::NoConnection};
    }
    CURL* c = easy.get();
    Received got{.reply = {}, .max_bytes = ask.max_bytes};
    std::unique_ptr<curl_slist, EndList> headers;
    for (const auto& h : ask.headers) {
        curl_slist* longer = curl_slist_append(headers.get(), (h.name + ": " + h.value).c_str());
        if (!longer) break;
        (void)headers.release();  // it is part of the longer one
        headers.reset(longer);
    }
    curl_easy_setopt(c, CURLOPT_URL, ask.url.c_str());
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, ask.url.starts_with("https://") ? "https" : "http");
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 0L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(c, CURLOPT_SSLVERSION, static_cast<long>(CURL_SSLVERSION_TLSv1_2));
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);  // signals and threads do not mix
    curl_easy_setopt(c, CURLOPT_USERAGENT, "Boron");
    curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, "");  // whatever it can unpack
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, headers.get());
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT_MS, static_cast<long>(ask.connect_within.count()));
    curl_easy_setopt(c, CURLOPT_TIMEOUT_MS, static_cast<long>(ask.answer_within.count()));
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, TakeBody);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &got);
    curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, TakeHeader);
    curl_easy_setopt(c, CURLOPT_HEADERDATA, &got);
    if (!ask.url.starts_with("https://")) curl_easy_setopt(c, CURLOPT_PROXY, "");  // this computer is never behind one
    if (!ask.body.empty()) {
        curl_easy_setopt(c, CURLOPT_POST, 1L);
        curl_easy_setopt(c, CURLOPT_POSTFIELDS, ask.body.c_str());
        curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(ask.body.size()));
    }

    curl_multi_add_handle(multi, c);
    {
        const std::scoped_lock hold(state.lock);
        state.waiting = multi;
    }
    int running = 1;
    CURLMcode ok = CURLM_OK;
    while (running && ok == CURLM_OK && !state.cancelled) {
        ok = curl_multi_perform(multi, &running);
        if (running && ok == CURLM_OK && !state.cancelled) ok = curl_multi_poll(multi, nullptr, 0, 1000, nullptr);
    }
    CURLcode result = running ? CURLE_ABORTED_BY_CALLBACK : CURLE_RECV_ERROR;
    int left = 0;
    while (const CURLMsg* message = curl_multi_info_read(multi, &left)) {
        if (message->msg == CURLMSG_DONE) result = message->data.result;
    }
    {
        const std::scoped_lock hold(state.lock);
        state.waiting = nullptr;
    }
    long status = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    curl_multi_remove_handle(multi, c);
    curl_multi_cleanup(multi);

    if (running && state.cancelled) return {.failure = Failure::Cancelled};
    if (got.too_large) return {.failure = Failure::TooLarge};
    if (result != CURLE_OK) return {.failure = MeaningOf(result)};
    got.reply.status = static_cast<int>(status);
    return std::move(got.reply);
}

void Call::Run(const std::shared_ptr<State>& state) {
    Reply reply = IsAllowed(state->request) ? Fetch(*state) : Reply{.failure = Failure::NotAllowed};
    const std::scoped_lock hold(state->lock);
    state->reply = std::move(reply);
}

Call Send(Request request) {
    auto state = std::make_shared<Call::State>();
    state->request = std::move(request);
    auto& all = AllRunning();
    {
        const std::scoped_lock hold(all.lock);
        ++all.count;
    }
    // Not waited for by whoever cancels it, because looking up an address cannot be interrupted.
    std::thread([state] {
        Call::Run(state);
        auto& r = AllRunning();
        const std::scoped_lock hold(r.lock);
        --r.count;
        r.less.notify_all();
    }).detach();
    return Call(std::move(state));
}

std::optional<Reply> Call::Poll() {
    if (!state_) return std::nullopt;
    const std::scoped_lock hold(state_->lock);
    return std::exchange(state_->reply, std::nullopt);
}

void Call::Cancel() {
    if (!state_) return;
    state_->cancelled = true;
    const std::scoped_lock hold(state_->lock);
    if (state_->waiting) curl_multi_wakeup(state_->waiting);
}

Call& Call::operator=(Call&& other) noexcept {
    if (this != &other) {
        Cancel();
        state_ = std::move(other.state_);
    }
    return *this;
}

Call::~Call() { Cancel(); }

}  // namespace boron::internet
