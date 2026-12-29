#include "local_link/system.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <poll.h>
#include <pwd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

// macOS and Linux.
namespace boron::local_link {

namespace {

bool AddressOf(const std::filesystem::path& file, sockaddr_un& out) {
    const std::string path = file.string();
    if (path.size() > kLongestSocketPath) return false;
    out = {};
    out.sun_family = AF_UNIX;
    std::memcpy(out.sun_path, path.c_str(), path.size() + 1);
    return true;
}

// Not for programs that this one starts, and writing to someone who is gone is an error instead of the end.
int Prepared(int fd) {
    if (fd < 0) return -1;
    fcntl(fd, F_SETFD, FD_CLOEXEC);
#if defined(__APPLE__)
    const int on = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
    return fd;
}

#if defined(__APPLE__)
constexpr int kSendFlags = 0;
#else
constexpr int kSendFlags = MSG_NOSIGNAL;
#endif

bool WaitFor(std::intptr_t handle, short what, int milliseconds) {
    pollfd p{static_cast<int>(handle), what, 0};
    return poll(&p, 1, milliseconds) > 0;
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
    if (handle_ != kNone) close(static_cast<int>(handle_));
    handle_ = kNone;
}

Socket Socket::Listen(const std::filesystem::path& file) {
    sockaddr_un address;
    if (!AddressOf(file, address)) return {};
    Socket out(Prepared(socket(AF_UNIX, SOCK_STREAM, 0)));
    const int fd = static_cast<int>(out.handle_);
    // Nobody can call before listen(), so it is private by then.
    if (!out || bind(fd, reinterpret_cast<const sockaddr*>(&address), sizeof address) != 0) return {};
    if (chmod(address.sun_path, S_IRUSR | S_IWUSR) != 0 || listen(fd, 8) != 0) return {};
    return out;
}

Socket Socket::Connect(const std::filesystem::path& file) {
    sockaddr_un address;
    if (!AddressOf(file, address)) return {};
    Socket out(Prepared(socket(AF_UNIX, SOCK_STREAM, 0)));
    if (!out || connect(static_cast<int>(out.handle_), reinterpret_cast<const sockaddr*>(&address), sizeof address) != 0) return {};
    return out;
}

Socket Socket::Accept(int milliseconds) const {
    if (!WaitFor(handle_, POLLIN, milliseconds)) return {};
    return Socket(Prepared(accept(static_cast<int>(handle_), nullptr, nullptr)));
}

bool Socket::Send(std::string_view bytes) const {
    while (!bytes.empty()) {
        const ssize_t n = send(static_cast<int>(handle_), bytes.data(), bytes.size(), kSendFlags);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        bytes.remove_prefix(static_cast<size_t>(n));
    }
    return true;
}

Socket::Got Socket::Receive(std::string& add_to, int milliseconds) const {
    if (!WaitFor(handle_, POLLIN, milliseconds)) return Got::Nothing;
    char buffer[16384];
    const ssize_t n = recv(static_cast<int>(handle_), buffer, sizeof buffer, 0);
    if (n < 0 && (errno == EINTR || errno == EAGAIN)) return Got::Nothing;
    if (n <= 0) return Got::Closed;
    add_to.append(buffer, static_cast<size_t>(n));
    return Got::Some;
}

std::filesystem::path UserFolder() {
    // An app that starts this one may leave out HOME.
    const char* home = std::getenv("HOME");
    if (!home || !*home) {
        const passwd* user = getpwuid(getuid());
        home = user ? user->pw_dir : nullptr;
    }
    if (!home || !*home) return {};
#if defined(__APPLE__)
    return std::filesystem::path(home) / "Library" / "Application Support";
#else
    return std::filesystem::path(home) / ".local" / "share";
#endif
}

bool MakePrivateFolder(const std::filesystem::path& folder) {
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    return chmod(folder.c_str(), S_IRWXU) == 0;
}

bool WritePrivateFile(const std::filesystem::path& file, std::string_view text) {
    unlink(file.c_str());
    const int fd = open(file.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, S_IRUSR | S_IWUSR);
    if (fd < 0) return false;
    const bool written = write(fd, text.data(), text.size()) == static_cast<ssize_t>(text.size());
    return close(fd) == 0 && written;
}

}  // namespace boron::local_link
