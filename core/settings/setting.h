#pragma once

#include "core/scene_data.h"

#include <nlohmann/json_fwd.hpp>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// Every setting of a project, with its name, unit and limits. The Inspector and the tools of an AI both read them here,
// so neither can do what the other cannot.
//
// To add one: a line in the function of what it belongs to, in scene_settings.cpp, project_settings.cpp or the file of
// its kind in core/components/, and a row in the Inspector.
namespace boron::core {

struct Limits {
    double min = 0, max = 1;
    double slider_min = 0, slider_max = 0;  // the usual values. The same = no slider
    std::string_view unit = {};
    bool scientific = false;                // often a number like 3e-4
    // Of three numbers, while they are dragged.
    float step = 0.01f;
    int decimals = 3;
};

struct Choice {
    std::vector<std::string> names;
    int now = 0;
    std::function<void(int)> set;
    std::vector<std::string> ids = {};  // of things in the project, which can have the same name

    void Add(std::string name, std::string id) {
        names.push_back(std::move(name));
        ids.push_back(std::move(id));
    }
    int IndexOf(std::string_view id) const;  // 0 when it is not there
};

struct Setting {
    std::string_view name;  // the key of its text
    std::variant<float*, uint32_t*, bool*, Vec3*, Choice> value;
    Limits limits = {};
    std::function<void()> then = {};           // after a change: puts in order what depends on it
    std::optional<double> counts_as = {};      // when that is not the number itself
};

// Where the settings that belong to nothing in the scene are.
inline constexpr std::string_view kEnvironmentSettings = kEnvironmentId, kProjectSettings = kProjectId;

// Those of an entity, or of one of the two above, that do something as it is now. They point into `p`, so they are only
// good until the next change.
std::vector<Setting> SettingsOf(ProjectData& p, std::string_view id);
Setting* FindSetting(std::vector<Setting>& settings, std::string_view name);

// What it is set to: "20 N", "On", "Rubber".
std::string ValueText(const Setting& s);
// What it can be set to: "0 to 100 %".
std::string LimitsText(const Setting& s);
// Sets it to what a person or an AI wrote. Returns what is wrong with that, or nothing.
std::string SetValue(Setting& s, const nlohmann::json& value);

// "0.25" or "0.25 kg" when the unit is kg, or a number itself. Nothing for anything else.
std::optional<double> ReadNumber(const nlohmann::json& value, std::string_view unit = {});
// Three numbers in a list, or "1, 2, 3".
std::optional<Vec3> ReadPoint(const nlohmann::json& value);
std::string PointText(const Vec3& value);

}  // namespace boron::core
