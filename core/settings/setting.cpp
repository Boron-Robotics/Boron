#include "core/settings/setting.h"

#include "core/numbers.h"
#include "core/settings/names.h"
#include "core/text.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace boron::core {

using nlohmann::json;

namespace {

template <class... Ts>
struct Cases : Ts... {
    using Ts::operator()...;
};

std::string WithUnit(std::string text, std::string_view unit) { return unit.empty() ? text : text + (unit.starts_with('/') || unit == "%" ? "" : " ") + std::string(unit); }

std::string RangeText(const Limits& l) {
    if (std::isfinite(l.min) && std::isfinite(l.max)) return WithUnit(Say("common.from_to", {{"from", FormatNumber(l.min)}, {"to", FormatNumber(l.max)}}), l.unit);
    if (std::isfinite(l.min)) return WithUnit(Say("setting_value.at_least", {{"min", FormatNumber(l.min)}}), l.unit);
    return Word("setting_value.any_number");
}

std::string Names(const Choice& c) {
    std::string out;
    for (const auto& name : c.names) out += (out.empty() ? "" : ", ") + name;
    return out;
}

std::optional<bool> ReadToggle(const json& value) {
    if (value.is_boolean()) return value.get<bool>();
    if (value.is_number()) return value == 1 ? std::optional(true) : value == 0 ? std::optional(false) : std::nullopt;
    if (!value.is_string()) return std::nullopt;
    const auto& text = value.get_ref<const std::string&>();
    for (const char* yes : {"on", "true", "yes", "1"}) if (SameName(text, yes)) return true;
    for (const char* no : {"off", "false", "no", "0"}) if (SameName(text, no)) return false;
    return std::nullopt;
}

}  // namespace

int Choice::IndexOf(std::string_view id) const {
    const auto it = std::find(ids.begin(), ids.end(), id);
    return it == ids.end() ? 0 : static_cast<int>(it - ids.begin());
}

Setting* FindSetting(std::vector<Setting>& settings, std::string_view name) {
    const auto it = std::find_if(settings.begin(), settings.end(), [&](const Setting& s) { return s.name == name; });
    return it == settings.end() ? nullptr : &*it;
}

std::string ValueText(const Setting& s) {
    const auto number = [&](double v) { return WithUnit(FormatNumber(s.counts_as.value_or(v)), s.limits.unit); };
    return std::visit(Cases{
        [&](float* v) { return number(*v); },
        [&](uint32_t* v) { return number(*v); },
        [](bool* v) { return std::string(Word(*v ? "common.on_title" : "common.off_title")); },
        [](Vec3* v) { return PointText(*v); },
        [](const Choice& c) { return c.now >= 0 && c.now < static_cast<int>(c.names.size()) ? c.names[static_cast<size_t>(c.now)] : std::string(); },
    }, s.value);
}

std::string LimitsText(const Setting& s) {
    return std::visit(Cases{
        [&](float*) { return RangeText(s.limits); },
        [&](uint32_t*) { return RangeText(s.limits); },
        [](bool*) { return std::string(Word("setting_value.on_or_off")); },
        [&](Vec3*) { return Say("setting_value.three", {{"range", RangeText(s.limits)}}); },
        [](const Choice& c) { return Names(c); },
    }, s.value);
}

std::string SetValue(Setting& s, const json& value) {
    const std::string name = Word(s.name);
    const auto wrong = [&] { return Say("setting_value.wrong", {{"setting", name}, {"allowed", LimitsText(s)}}); };
    const auto fits = [&](double v) { return v >= s.limits.min - 1e-9 && v <= s.limits.max + 1e-9; };
    const std::string why = std::visit(Cases{
        [&](float* v) {
            const auto n = ReadNumber(value, s.limits.unit);
            if (!n || !fits(*n)) return wrong();
            *v = static_cast<float>(*n);
            return std::string();
        },
        [&](uint32_t* v) {
            const auto n = ReadNumber(value, s.limits.unit);
            if (!n || !fits(*n) || *n != std::floor(*n)) return wrong();
            *v = static_cast<uint32_t>(*n);
            return std::string();
        },
        [&](bool* v) {
            const auto on = ReadToggle(value);
            if (!on) return wrong();
            *v = *on;
            return std::string();
        },
        [&](Vec3* v) {
            const auto point = ReadPoint(value);
            if (!point || !std::all_of(point->begin(), point->end(), fits)) return wrong();
            *v = *point;
            return std::string();
        },
        [&](Choice& c) {
            if (const auto on = c.names.size() == 2 ? ReadToggle(value) : std::nullopt; on && SameName(c.names[0], Word("common.off_title"))) {
                c.set(c.now = *on);
                return std::string();
            }
            if (!value.is_string()) return wrong();
            const auto& text = value.get_ref<const std::string&>();
            int found = -1, same = 0;
            for (size_t i = 0; i < c.names.size(); ++i) {
                if (i < c.ids.size() && !text.empty() && c.ids[i] == text) return c.set(c.now = static_cast<int>(i)), std::string();
                if (SameName(c.names[i], text)) found = static_cast<int>(i), ++same;
            }
            if (same > 1) return Say("setting_value.several", {{"name", text}, {"count", same}});
            if (found < 0) return wrong();
            c.set(c.now = found);
            return std::string();
        },
    }, s.value);
    if (why.empty()) {
        s.counts_as.reset();
        if (s.then) s.then();
    }
    return why;
}

std::optional<double> ReadNumber(const json& value, std::string_view unit) {
    if (value.is_number()) return std::isfinite(value.get<double>()) ? std::optional(value.get<double>()) : std::nullopt;
    return value.is_string() ? ParseNumber(value.get_ref<const std::string&>(), unit) : std::nullopt;
}

std::optional<Vec3> ReadPoint(const json& value) {
    Vec3 out;
    if (value.is_array()) {
        if (value.size() != 3) return std::nullopt;
        for (size_t i = 0; i < 3; ++i) {
            const auto n = ReadNumber(value[i]);
            if (!n) return std::nullopt;
            out[i] = static_cast<float>(*n);
        }
        return out;
    }
    if (!value.is_string()) return std::nullopt;
    std::string text = value.get<std::string>();
    for (char& c : text) if (c == ',' || c == ';' || c == '[' || c == ']') c = ' ';
    size_t at = 0;
    for (float& v : out) {
        at = text.find_first_not_of(' ', at);
        if (at == std::string::npos) return std::nullopt;
        const size_t end = std::min(text.find(' ', at), text.size());
        const auto n = ParseNumber(std::string_view(text).substr(at, end - at));
        if (!n) return std::nullopt;
        v = static_cast<float>(*n);
        at = end;
    }
    return text.find_first_not_of(' ', at) == std::string::npos ? std::optional(out) : std::nullopt;
}

std::string PointText(const Vec3& v) { return FormatNumber(v[0]) + ", " + FormatNumber(v[1]) + ", " + FormatNumber(v[2]); }

}  // namespace boron::core
