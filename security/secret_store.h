#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

// Keeps secrets such as keys in the password storage of the system, never in a file of Boron. This folder knows nothing
// about what they are for, and uses no other part of Boron.
namespace boron::security {

enum class Kept : uint8_t {
    Safely,       // by the system
    UntilClosed,  // only as long as Boron runs, because this system has no storage that works
    No,           // the system or the user refused
};

struct Secret {
    enum class State : uint8_t { Found, None, Refused };
    State state = State::None;
    std::string value = {};
};

// All of these may be called from any thread. The system may ask the user first, and they wait for that.
class SecretStore {
public:
    virtual ~SecretStore() = default;
    // Replaces what was there under this name.
    virtual Kept Save(std::string_view name, std::string_view secret) = 0;
    virtual Secret Read(std::string_view name) = 0;
    // Also true when there was nothing.
    virtual bool Remove(std::string_view name) = 0;
};

// Keychain on macOS, Credential Manager on Windows, the Secret Service on Linux. `owner` is the program, as the system shows it.
std::shared_ptr<SecretStore> SystemStore(std::string owner);
// Forgets everything when it is gone. For tests, and for a Linux without storage.
std::shared_ptr<SecretStore> MemoryStore();

}  // namespace boron::security
