#pragma once

#include <imgui.h>

#include <span>

// The folders that every Content Browser has. Folders of the user's own models are below kImported.
// The paths are the same in every language; what the user reads is `text`.
namespace boron::studio {

namespace content_folder {
inline constexpr const char* kRoot = "Content";
inline constexpr const char* kImported = "Content/Imported";
inline constexpr const char* kEngines = "Content/Engines";
inline constexpr const char* kSensors = "Content/Sensors";
inline constexpr const char* kTriggers = "Content/Triggers";
inline constexpr const char* kEnvironment = "Content/Environment";
inline constexpr const char* kTerrains = "Content/Terrains";
inline constexpr const char* kBlueprints = "Content/Blueprints";
inline constexpr const char* kCheckpoints = "Content/Checkpoints";
}  // namespace content_folder

struct FixedFolder {
    const char* path;
    const char* text;  // the key of its name
    ImVec4 color;
};
// In the order of the tree.
std::span<const FixedFolder> FixedFolders();

}  // namespace boron::studio
