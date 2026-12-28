#pragma once

#include <cstdlib>
#include <filesystem>
#include <string>

namespace boron::tests {

// The app's settings in a folder of the test, for as long as this lives.
struct ConfigFolder {
    explicit ConfigFolder(const std::filesystem::path& path) : old(std::getenv("BORON_CONFIG_DIR") ? std::getenv("BORON_CONFIG_DIR") : "") { Set(path.string()); }
    ~ConfigFolder() { Set(old); }
    ConfigFolder(const ConfigFolder&) = delete;
    ConfigFolder& operator=(const ConfigFolder&) = delete;
    // Empty for the user's own.
    static void Set(const std::string& value) {
#if defined(_WIN32)
        _putenv_s("BORON_CONFIG_DIR", value.c_str());
#else
        value.empty() ? unsetenv("BORON_CONFIG_DIR") : setenv("BORON_CONFIG_DIR", value.c_str(), 1);
#endif
    }
    std::string old;
};

}  // namespace boron::tests
