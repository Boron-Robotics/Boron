#include "local_link/system.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>

#include <winsock2.h>
// After winsock2.h.
#include <afunix.h>

// Windows, since 10. Whatever is in the folders of a user can only be opened by that user there, so files need nothing more.
namespace boron::local_link {

namespace {

bool Ready() {
    static const bool ready = [] {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ready;
}

SOCKET Native(std::intptr_t handle) { return static_cast<SOCKET>(handle); }

bool AddressOf(const std::filesystem::path& file, sockaddr_un& out) {
    const auto path = file.u8string();
    if (path.size() > kLongestSocketPath) return false;
    out = {};
    out.sun_family = AF_UNIX;
    std::memcpy(out.sun_path, path.data(), path.size());
    return true;
}

SOCKET NewSocket() {
    const SOCKET s = Ready() ? socket(AF_UNIX, SOCK_STREAM, 0) : INVALID_SOCKET;
    if (s != INVALID_SOCKET) SetHandleInformation(reinterpret_cast<HANDLE>(s), HANDLE_FLAG_INHERIT, 0);
    return s;
}

bool WaitForInput(std::intptr_t handle, int milliseconds) {
    WSAPOLLFD p{Native(handle), POLLRDNORM, 0};
    return WSAPoll(&p, 1, milliseconds) > 0;
}

}  // namespace

Socket& Socket::operator=(Socket&& other) noexcept {
    if (this != &other) {
        Close();
        std::swap(handle_, other.handle_);
    }
    return *this;
}

void Socket::Close() noexcept {
    if (handle_ != kNone) closesocket(Native(handle_));
    handle_ = kNone;
}

Socket Socket::Listen(const std::filesystem::path& file) {
    sockaddr_un address;
    if (!AddressOf(file, address)) return {};
    Socket out(static_cast<std::intptr_t>(NewSocket()));
    if (!out || bind(Native(out.handle_), reinterpret_cast<const sockaddr*>(&address), sizeof address) != 0 || listen(Native(out.handle_), 8) != 0) return {};
    return out;
}

Socket Socket::Connect(const std::filesystem::path& file) {
    sockaddr_un address;
    if (!AddressOf(file, address)) return {};
    Socket out(static_cast<std::intptr_t>(NewSocket()));
    if (!out || connect(Native(out.handle_), reinterpret_cast<const sockaddr*>(&address), sizeof address) != 0) return {};
    return out;
}

Socket Socket::Accept(int milliseconds) const {
    if (!WaitForInput(handle_, milliseconds)) return {};
    return Socket(static_cast<std::intptr_t>(accept(Native(handle_), nullptr, nullptr)));
}

bool Socket::Send(std::string_view bytes) const {
    while (!bytes.empty()) {
        const int n = send(Native(handle_), bytes.data(), static_cast<int>(std::min<size_t>(bytes.size(), 1u << 20)), 0);
        if (n <= 0) return false;
        bytes.remove_prefix(static_cast<size_t>(n));
    }
    return true;
}

Socket::Got Socket::Receive(std::string& add_to, int milliseconds) const {
    if (!WaitForInput(handle_, milliseconds)) return Got::Nothing;
    char buffer[16384];
    const int n = recv(Native(handle_), buffer, sizeof buffer, 0);
    if (n <= 0) return Got::Closed;
    add_to.append(buffer, static_cast<size_t>(n));
    return Got::Some;
}

std::filesystem::path UserFolder() {
    const wchar_t* folder = _wgetenv(L"LOCALAPPDATA");
    return folder ? std::filesystem::path(folder) : std::filesystem::path();
}

bool MakePrivateFolder(const std::filesystem::path& folder) {
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    return std::filesystem::is_directory(folder, ec);
}

bool WritePrivateFile(const std::filesystem::path& file, std::string_view text) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    return static_cast<bool>(out.flush());
}

}  // namespace boron::local_link
