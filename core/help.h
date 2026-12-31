#pragma once

#include "core/scene_data.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

// What Boron explains: every setting of a project, and every kind of sensor and engine with its options. The question
// marks show it to a person, the tool help.read to an AI. The texts are in assets/help/: settings.json, and one file for
// each kind in sensors/ and engines/, named like its text in "kind." of en.json. What several kinds have in common is in
// shared.json there.
namespace boron::core {

// The explanation of one setting. `higher` and `lower` say what changing it does.
struct HelpItem {
    std::string title;  // the label of the setting
    std::string text, higher, lower;
    std::vector<std::string> also;  // what it explains under other names: an AI sets each group of a mask by itself
};
struct HelpSection {
    std::string title;
    std::vector<HelpItem> items;
};
// By its title.
const HelpItem* FindHelp(std::span<const HelpSection> sections, std::string_view title);

// About the settings of a project.
const std::vector<HelpSection>& SettingHelpTexts();

// About one kind of sensor or engine. The first section says what it does, the others explain its options.
struct ComponentPage {
    const char* name;  // the key of its text, "kind.sonar.name"
    bool engine;
    int kind;          // SensorKind or EngineKind
    std::vector<HelpSection> sections;
};
// Engines first, then sensors, each in the order of their kinds.
const std::vector<ComponentPage>& ComponentPages();
// The page about an engine or sensor of the project, or null for anything else.
const ComponentPage* PageOf(const ProjectData& p, std::string_view id);

}  // namespace boron::core
