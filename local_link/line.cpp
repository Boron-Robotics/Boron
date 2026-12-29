#include "local_link/line.h"

#include <algorithm>
#include <array>

namespace boron::local_link {

namespace {
constexpr size_t kHead = 4;  // bytes in front of every text that say how long it is, the smallest first
}  // namespace

bool Line::Send(std::string_view text) {
    if (!socket_ || text.size() > kLongest) return false;
    std::string out;
    out.reserve(kHead + text.size());
    for (size_t i = 0; i < kHead; ++i) out += static_cast<char>(text.size() >> (8 * i) & 0xff);
    out += text;
    if (socket_.Send(out)) return true;
    Close();
    return false;
}

std::optional<std::string> Line::Receive(std::chrono::milliseconds wait, size_t longest) {
    using Clock = std::chrono::steady_clock;
    const auto until = Clock::now() + wait;
    while (socket_) {
        if (arrived_.size() >= kHead) {
            size_t size = 0;
            for (size_t i = 0; i < kHead; ++i) size |= static_cast<size_t>(static_cast<unsigned char>(arrived_[i])) << (8 * i);
            if (size > longest) break;
            if (arrived_.size() >= kHead + size) {
                std::string text = arrived_.substr(kHead, size);
                arrived_.erase(0, kHead + size);
                return text;
            }
        }
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(until - Clock::now()).count();
        const auto got = socket_.Receive(arrived_, static_cast<int>(std::clamp<long long>(left, 0, 60'000)));
        if (got == Socket::Got::Closed) break;
        if (got == Socket::Got::Nothing && Clock::now() >= until) return std::nullopt;
    }
    Close();
    return std::nullopt;
}

}  // namespace boron::local_link
