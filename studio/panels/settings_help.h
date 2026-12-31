#pragma once

#include "studio/panels/help_window.h"

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace boron::core {
struct ProjectData;
}

namespace boron::studio {

// From assets/help/settings.json.
const std::vector<HelpSection>& SettingHelpTexts();
const HelpItem* FindSettingHelp(std::string_view title);

// Every setting of the project as text, by its label.
HelpValues SettingValuesOf(const core::ProjectData& p);

// The Settings Help window: all settings on one page, opened at one of them by its question mark.
class SettingsHelp {
public:
    // Adds the question marks to the settings that `rows` draws.
    void Marks(const std::function<void()>& rows);
    void Open(std::string_view title = {}) { window_.Open(title); }
    // `measured` are values that do not belong to the project, such as free memory.
    void Render(const core::ProjectData& p, const std::vector<std::pair<std::string, std::string>>& measured);

    bool IsOpen() const noexcept { return window_.IsOpen(); }
    const std::string& Shown() const noexcept { return window_.Shown(); }

private:
    HelpWindow window_{"##settings_help"};
};

}  // namespace boron::studio
