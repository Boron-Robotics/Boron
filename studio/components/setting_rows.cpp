#include "studio/components/setting_rows.h"

#include "core/text.h"
#include "studio/ui/components.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace boron::studio {

using namespace ui;
using core::Word;

namespace {

NumberProps PropsOf(const core::Limits& l) {
    return {.min = l.min, .max = l.max, .slider_min = l.slider_min, .slider_max = l.slider_max, .unit = l.unit, .scientific = l.scientific};
}

template <typename T>
bool NumberRow(const char* id, const core::Setting& s, T* value) {
    T shown = static_cast<T>(s.counts_as.value_or(static_cast<double>(*value)));
    if (!PropertyNumber(id, Word(s.name), &shown, PropsOf(s.limits))) return false;
    *value = shown;
    return true;
}

bool PointRow(const char* id, const core::Setting& s, core::Vec3* value) {
    const std::string format = "%." + std::to_string(s.limits.decimals) + "f";
    if (!PropertyVec3(id, Word(s.name), value->data(), s.limits.step, format.c_str())) return false;
    for (float& v : *value) v = static_cast<float>(std::clamp<double>(v, s.limits.min, s.limits.max));
    return true;
}

bool ChoiceRow(const char* id, const core::Setting& s, const core::Choice& choice, float width, std::span<const char* const> names) {
    std::vector<const char*> own;
    if (names.empty()) for (const auto& name : choice.names) own.push_back(name.c_str());
    int at = choice.now;
    if (!PropertySelect(id, Word(s.name), &at, names.empty() ? std::span<const char* const>(own) : names, width)) return false;
    choice.set(at);
    return true;
}

}  // namespace

bool SettingRow(core::Setting& s, float width, std::span<const char* const> names) {
    const std::string id(s.name);
    bool changed = false;
    if (auto* const* v = std::get_if<float*>(&s.value)) changed = NumberRow(id.c_str(), s, *v);
    else if (auto* const* n = std::get_if<uint32_t*>(&s.value)) changed = NumberRow(id.c_str(), s, *n);
    else if (auto* const* on = std::get_if<bool*>(&s.value)) changed = PropertyToggle(id.c_str(), Word(s.name), *on);
    else if (auto* const* point = std::get_if<core::Vec3*>(&s.value)) changed = PointRow(id.c_str(), s, *point);
    else changed = ChoiceRow(id.c_str(), s, std::get<core::Choice>(s.value), width, names);
    if (changed && s.then) s.then();
    return changed;
}

bool SettingRows::Row(std::string_view name, float width, std::span<const char* const> names) {
    core::Setting* s = core::FindSetting(settings_, name);
    if (!s || !SettingRow(*s, width, names)) return false;
    settings_ = list_();  // others can depend on it
    return true;
}

}  // namespace boron::studio
