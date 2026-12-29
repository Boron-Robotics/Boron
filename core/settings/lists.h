#pragma once

#include "core/settings/setting.h"

// The settings of every kind of thing, for whoever has one at hand. SettingsOf() finds the right one by id.
namespace boron::core {

std::vector<Setting> TriggerSettings(TriggerVolume& t);
std::vector<Setting> ObstacleSettings(Obstacle& o);
std::vector<Setting> PartSettings(RobotPart& part);
std::vector<Setting> EngineSettings(const ProjectData& p, EngineMount& e);
std::vector<Setting> SensorSettings(const ProjectData& p, SensorMount& s);
std::vector<Setting> RobotSettings(ProjectData& p);

std::vector<Setting> EnvironmentSettings(SimulationSettings& s);
std::vector<Setting> ComputeSettings(SimulationSettings& s);
std::vector<Setting> TrainerSettingsList(TrainerSettings& t);
// Some only count when objects have to reach a goal.
std::vector<Setting> RewardSettingsList(const ProjectData& p, RewardSettings& r);

}  // namespace boron::core
