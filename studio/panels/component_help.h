#pragma once

#include "core/help.h"
#include "core/scene_data.h"
#include "studio/panels/help_window.h"

#include <array>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

// Explains every kind of sensor and engine: what it does, what the brain reads and sends, and each of its options. What
// it says is in core/help.h.
namespace boron::studio {

// The settings of an engine or sensor as text, by their label.
HelpValues ComponentValuesOf(core::ProjectData& p, std::string_view id);
// Those that a new one starts with.
const HelpValues& NewComponentValues(const core::ComponentPage& page);

class ComponentHelp {
public:
    ComponentHelp();
    // Adds the question marks to the rows of the selected engine or sensor. The one of its kind opens the page at the top.
    void Marks(const core::ProjectData& p, std::string_view selected, const std::function<void()>& rows);
    // The help of engines or of sensors, at the page of what is selected if it is one, or at the last one.
    void Open(const core::ProjectData& p, std::string_view selected, bool engines);
    void Render(core::ProjectData& p, std::string_view selected);

    bool IsOpen() const noexcept { return window_.IsOpen(); }
    const std::string& Shown() const noexcept { return window_.Shown(); }
    const core::ComponentPage& Page() const { return core::ComponentPages()[last_[engines_]]; }

private:
    void Show(const core::ComponentPage& page, std::string_view title);

    HelpWindow window_{"##component_help"};
    bool engines_ = false;
    std::array<size_t, 2> last_;  // the page shown last, of sensors and of engines
};

}  // namespace boron::studio
