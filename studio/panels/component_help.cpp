#include "studio/panels/component_help.h"

#include "core/scene_ops.h"
#include "core/settings/setting.h"
#include "core/text.h"
#include "studio/ui/components.h"

#include <algorithm>

namespace boron::studio {

using core::ComponentPage;
using core::ComponentPages;
using core::PageOf;
using core::Word;

HelpValues ComponentValuesOf(core::ProjectData& p, std::string_view id) {
    HelpValues out;
    for (const auto& s : core::SettingsOf(p, id)) out.emplace(Word(s.name), core::ValueText(s));
    return out;
}

const HelpValues& NewComponentValues(const ComponentPage& page) {
    static const auto all = [] {
        std::vector<HelpValues> out;
        for (const auto& one : ComponentPages()) {
            core::ProjectData p;
            core::AddRobot(p, {0, 0, 0});
            const std::string part = core::AddObstacle(p, core::ProxyShape::Box, {0, 0, 0});
            core::MoveEntity(p, part, core::kRobotId);
            const std::string id = one.engine ? core::AddEngine(p, static_cast<core::EngineKind>(one.kind), part) : core::AddSensor(p, static_cast<core::SensorKind>(one.kind), part);
            out.push_back(ComponentValuesOf(p, id));
        }
        return out;
    }();
    return all[static_cast<size_t>(&page - ComponentPages().data())];
}

ComponentHelp::ComponentHelp() {
    const auto& pages = ComponentPages();
    for (const bool engine : {false, true}) {
        last_[engine] = static_cast<size_t>(std::find_if(pages.begin(), pages.end(), [&](const auto& page) { return page.engine == engine; }) - pages.begin());
    }
}

void ComponentHelp::Show(const ComponentPage& page, std::string_view title) {
    engines_ = page.engine;
    last_[engines_] = static_cast<size_t>(&page - ComponentPages().data());
    window_.Open(title);
}

void ComponentHelp::Marks(const core::ProjectData& p, std::string_view selected, const std::function<void()>& rows) {
    const ComponentPage* page = PageOf(p, selected);
    if (!page) return rows();
    const auto has = [&](std::string_view label) { return core::FindHelp(page->sections, label) != nullptr; };
    const std::string clicked = window_.Marks(has, page == &Page(), rows);
    if (!clicked.empty()) Show(*page, clicked == Word("field.kind") ? "" : std::string_view(clicked));
}

void ComponentHelp::Open(const core::ProjectData& p, std::string_view selected, bool engines) {
    const ComponentPage* page = PageOf(p, selected);
    Show(page && page->engine == engines ? *page : ComponentPages()[last_[engines]], {});
}

void ComponentHelp::Render(core::ProjectData& p, std::string_view selected) {
    if (!IsOpen()) return;
    const auto choose = [&](float width) {
        // Only the sensors, or only the engines.
        std::vector<const char*> names;
        std::vector<const ComponentPage*> pages;
        int at = 0;
        for (const auto& page : ComponentPages()) {
            if (page.engine != engines_) continue;
            if (&page == &Page()) at = static_cast<int>(pages.size());
            pages.push_back(&page);
            names.push_back(Word(page.name));
        }
        if (ui::PropertySelect("kind", Word("help.about"), &at, names, width * 0.6f)) Show(*pages[static_cast<size_t>(at)], {});
    };
    const bool same = PageOf(p, selected) == &Page();
    window_.Render(engines_ ? Word("view.engines_help") : Word("view.sensors_help"), Page().sections, same ? ComponentValuesOf(p, selected) : HelpValues{}, NewComponentValues(Page()), choose, 24);
}

}  // namespace boron::studio
