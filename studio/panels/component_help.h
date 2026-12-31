#pragma once

#include "core/scene_data.h"
#include "studio/panels/help_window.h"

#include <array>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Explains every kind of sensor and engine: what it does, what the brain reads and sends, and each of its options. The
// texts of a kind are in assets/help/sensors/ or assets/help/engines/, in a file named like its text in "kind." of
// en.json. What several kinds have in common is in shared.json there.
namespace boron::studio {

struct ComponentPage {
    const char* name;  // the key of its text, "kind.sonar.name"
    bool engine;
    int kind;          // SensorKind or EngineKind
    std::vector<HelpSection> sections;
};
// Engines first, then sensors, each in the order of their kinds.
const std::vector<ComponentPage>& ComponentPages();
// The page about an engine or sensor of the project, or null for anything else.
const ComponentPage* PageOf(const core::ProjectData& p, std::string_view id);
// The settings of an engine or sensor as text, by their label.
HelpValues ComponentValuesOf(core::ProjectData& p, std::string_view id);
// Those that a new one starts with.
const HelpValues& NewComponentValues(const ComponentPage& page);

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
    const ComponentPage& Page() const { return ComponentPages()[last_[engines_]]; }

private:
    void Show(const ComponentPage& page, std::string_view title);

    HelpWindow window_{"##component_help"};
    bool engines_ = false;
    std::array<size_t, 2> last_;  // the page shown last, of sensors and of engines
};

}  // namespace boron::studio
