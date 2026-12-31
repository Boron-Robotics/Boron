#pragma once

#include "core/saved_names.h"

#include <cstdint>
#include <span>

// What Boron can show right after the start, for pictures of it: --view NAME. A folder such as Content/Sensors works too.
namespace boron::studio {

enum class StartView : uint8_t {
    None, Templates, Settings,                                          // Settings: of Boron without a project, else of the project
    Edit, Engine, Sensor, Thruster, Several, Search, List, Model, Help, Blueprint, Compile, Export, About,
    Preview, Air, Brain, Connect, ExportBrain, SafePower, Train,
};
inline constexpr core::SavedName<StartView> kStartViewNames[] = {
    {StartView::None, ""}, {StartView::Templates, "templates"}, {StartView::Settings, "settings"}, {StartView::Edit, "edit"},
    {StartView::Engine, "engine"}, {StartView::Sensor, "sensor"}, {StartView::Thruster, "thruster"}, {StartView::Several, "several"},
    {StartView::Search, "search"}, {StartView::List, "list"}, {StartView::Model, "model"}, {StartView::Help, "help"},
    {StartView::Blueprint, "blueprint"}, {StartView::Compile, "compile"}, {StartView::Export, "export"}, {StartView::About, "about"},
    {StartView::Preview, "preview"}, {StartView::Air, "air"}, {StartView::Brain, "brain"}, {StartView::Connect, "connect"},
    {StartView::ExportBrain, "exportbrain"}, {StartView::SafePower, "safepower"}, {StartView::Train, "train"}};
constexpr std::span<const core::SavedName<StartView>> NamesOf(StartView) { return kStartViewNames; }

}  // namespace boron::studio
