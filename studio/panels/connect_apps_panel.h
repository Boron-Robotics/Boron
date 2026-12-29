#pragma once

#include "studio/app_config.h"

#include <string>

namespace boron::studio {

// "Connect Apps": lets apps such as Claude or Antigravity control Boron, and shows how to add Boron to them. Boron never
// changes the settings of another app.
class ConnectAppsPanel {
public:
    void Open() noexcept { open_ = true, failed_ = false; }
    bool IsOpen() const noexcept { return open_; }
    void Render(AppConfigManager& config);

private:
    int shown_ = 0;  // of the apps
    bool open_ = false, failed_ = false;
};

// What the user copies into the settings of an app, for boron_mcp at this place.
std::string SettingsForApps(const std::string& program);
std::string CommandForClaudeCode(const std::string& program);

}  // namespace boron::studio
