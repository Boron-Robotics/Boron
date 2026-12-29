#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

// What macOS, Windows and Linux each do in their own way: unix_system.cpp and windows_system.cpp. The rest of this folder
// is the same everywhere.
namespace boron::local_link {

// One end of a line between two programs on this computer. It goes through a file that only this user may open, never
// through the network.
class Socket {
public:
    Socket() = default;
    Socket(Socket&& other) noexcept : handle_(other.handle_) { other.handle_ = kNone; }
    Socket& operator=(Socket&& other) noexcept;
    ~Socket() { Close(); }

    // Both give an empty one when it does not work.
    static Socket Listen(const std::filesystem::path& file);
    static Socket Connect(const std::filesystem::path& file);
    // The next one who calls, or an empty one after that time.
    Socket Accept(int milliseconds) const;

    bool Send(std::string_view bytes) const;  // all of them
    enum class Got : uint8_t { Some, Nothing, Closed };
    Got Receive(std::string& add_to, int milliseconds) const;  // whatever is there by then

    void Close() noexcept;
    explicit operator bool() const noexcept { return handle_ != kNone; }

private:
    static constexpr std::intptr_t kNone = -1;
    explicit Socket(std::intptr_t handle) noexcept : handle_(handle) {}
    std::intptr_t handle_ = kNone;
};
// The longest path that a socket can have, in bytes.
inline constexpr size_t kLongestSocketPath = 100;

// Where programs keep what belongs to this user, such as ~/Library/Application Support. Empty when that is unknown.
std::filesystem::path UserFolder();
// Both can be read by nobody else but this user.
bool MakePrivateFolder(const std::filesystem::path& folder);
bool WritePrivateFile(const std::filesystem::path& file, std::string_view text);

}  // namespace boron::local_link
