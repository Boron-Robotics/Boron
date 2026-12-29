#pragma once

#include "core/settings/lists.h"

#include <functional>
#include <span>
#include <string_view>
#include <vector>

namespace boron::studio {

// One row of the Inspector for a setting: a number, a switch, a list or three numbers. Returns whether the user changed it.
bool SettingRow(core::Setting& s, float width = 130, std::span<const char* const> names = {});

// The settings of one thing, drawn in any order. One that does nothing at the moment has no row.
class SettingRows {
public:
    explicit SettingRows(std::function<std::vector<core::Setting>()> list) : list_(std::move(list)), settings_(list_()) {}

    // `width` is that of a list, and `names` are other names for its choices.
    bool Row(std::string_view name, float width = 130, std::span<const char* const> names = {});
    bool Has(std::string_view name) { return core::FindSetting(settings_, name) != nullptr; }

private:
    std::function<std::vector<core::Setting>()> list_;
    std::vector<core::Setting> settings_;
};

}  // namespace boron::studio
