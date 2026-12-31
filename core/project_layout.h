#pragma once

#include "core/scene_data.h"

#include <vector>

// How project.json is built up: its sections, the lists in them, and the single values that do not belong to an entity.
// Saving, loading and the list of changes all go through here, so none of them can miss a value or call it differently.
// Entities have their own values listed in scene_json.cpp. Old projects have these names, so they never change.
namespace boron::core::project_layout {

inline constexpr const char* kVersion = "schema_version";

inline constexpr const char* kMetadata = "metadata";
inline constexpr const char* kSimulation = "simulation_settings";
inline constexpr const char* kEnvironment = "environment";
inline constexpr const char* kRobot = "robot_rig";
inline constexpr const char* kBlueprint = "blueprint";
inline constexpr const char* kRewards = "rewards";
inline constexpr const char* kTrainer = "trainer";

inline constexpr const char* kTerrain = "terrain";        // in kEnvironment
inline constexpr const char* kTriggers = "triggers";
inline constexpr const char* kObstacles = "obstacles";
inline constexpr const char* kContainers = "containers";  // in kEnvironment and in kRobot
inline constexpr const char* kParts = "parts";
inline constexpr const char* kEngines = "engines";
inline constexpr const char* kSensors = "sensors";

// Each calls `field(name, value)` for every one of its values.

inline constexpr auto kMetadataFields = [](auto& p, const auto& field) {
    field("name", p.name);
    field("template_id", p.made_from);
    field("pending_glb_import", p.pending_glb_import);
};
// In kSimulation. What the robot notices of it,
inline constexpr auto kTimeFields = [](auto& p, const auto& field) {
    field("physics_hz", p.sim.physics_hz);
    field("brain_hz", p.sim.brain_hz);
    field("max_episode_sec", p.sim.max_episode_sec);
};
// and what only changes how fast it learns.
inline constexpr auto kSpeedFields = [](auto& p, const auto& field) {
    field("parallel_instances", p.sim.parallel_instances);
    field("ui_friendly_priority", p.sim.ui_friendly_priority);
};
inline constexpr auto kTerrainFields = [](auto& p, const auto& field) {
    field("width", p.terrain_width);
    field("height", p.terrain_height);
    field("cell_size", p.terrain_cell_size);
    field("landscape", p.landscape);
};
// In kEnvironment
inline constexpr auto kWeatherFields = [](auto& p, const auto& field) {
    field("gravity", p.sim.gravity);
    field("base_wind", p.sim.base_wind);
    field("wind_gust_amplitude", p.sim.wind_gust_amplitude);
    field("wind_change", p.sim.wind_change);
    field("calm_near_ground", p.sim.calm_near_ground);
    field("ambient_temp_celsius", p.sim.ambient_temp_celsius);
    field("sunlight", p.sim.sunlight);
};
inline constexpr auto kRobotFields = [](auto& p, const auto& field) {
    field("exists", p.has_robot);
    field("name", p.robot_name);
    field("fixed", p.robot_fixed);
    field("transform", p.robot_pose);
};

std::vector<const char*> NamesIn(const auto& fields) {
    std::vector<const char*> out;
    const ProjectData p;
    fields(p, [&](const char* name, const auto&) { out.push_back(name); });
    return out;
}

}  // namespace boron::core::project_layout
