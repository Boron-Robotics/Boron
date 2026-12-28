#include "core/engine_control.h"

#include "core/scene_ops.h"

#include <algorithm>

namespace boron::core {

std::vector<const EngineMount*> NetworkEngines(const ProjectData& p) {
    std::vector<const EngineMount*> out;
    for (const auto& e : p.engines) if (e.in_network && !IsHidden(p, e.id) && !LeaderOf(p, e)) out.push_back(&e);
    return out;
}

const EngineMount* LeaderOf(const ProjectData& p, const EngineMount& e) {
    if (e.follows_id.empty() || e.follows_id == e.id) return nullptr;
    const auto it = std::find_if(p.engines.begin(), p.engines.end(), [&](const auto& o) { return o.id == e.follows_id; });
    return it == p.engines.end() || !it->follows_id.empty() || IsHidden(p, it->id) ? nullptr : &*it;
}

bool InNetwork(const ProjectData& p, const EngineMount& e) {
    const auto* leader = LeaderOf(p, e);
    return leader ? leader->in_network : e.in_network;
}

bool GoesToPosition(const EngineMount& e) { return e.to_position && HasLimits(e); }

float PositionFor(const EngineMount& e, float command) {
    const auto [lo, hi] = HoldLimits(e);
    const float rest = std::clamp(0.0f, lo, hi), c = std::clamp(command, -1.0f, 1.0f);
    return rest + c * (c < 0 ? rest - lo : hi - rest);
}

float CommandFor(const EngineMount& e, float position) {
    const auto [lo, hi] = HoldLimits(e);
    const float rest = std::clamp(0.0f, lo, hi), away = position - rest, room = away < 0 ? rest - lo : hi - rest;
    return room > 0 ? std::clamp(away / room, -1.0f, 1.0f) : 0.0f;
}

std::array<float, 2> PowerLimits(const EngineMount& e) {
    const float lo = std::clamp(e.power_min, -100.0f, 99.0f);
    return {lo, std::clamp(e.power_max, lo + 1, 100.0f)};
}

void SetUsualPowerLimits(EngineMount& e) {
    e.power_min = SpecOf(e.kind).power_min;
    e.power_max = 100;
}

float TopSpeed(const EngineMount& e) { return IsWheel(e) ? std::max(0.0f, e.max_speed) : 0.0f; }

std::array<float, 2> SafePowerLimits(const EngineMount& e) {
    const auto [lo, hi] = PowerLimits(e);
    return {std::min(lo, 0.0f), std::max(hi, 0.0f)};
}

std::array<float, 2> HoldLimits(const EngineMount& e) {
    if (!Moves(e)) return PowerLimits(e);
    if (HasLimits(e)) return {e.range_min, e.range_max};
    const float farthest = SpecOf(e.kind).farthest;
    return {-farthest, farthest};
}

float HoldValue(const EngineMount& e) {
    const auto [lo, hi] = HoldLimits(e);
    return std::clamp(e.hold, lo, hi);
}

float HoldValue(const ProjectData& p, const EngineMount& e) {
    const auto* leader = LeaderOf(p, e);
    if (!leader) return HoldValue(e);
    const float hold = HoldValue(*leader), share = e.follow_share / 100;
    const float command = share * (Moves(*leader) ? CommandFor(*leader, hold) : hold / 100);
    if (Moves(e)) return PositionFor(e, command);
    const auto [lo, hi] = HoldLimits(e);
    return std::clamp(100 * command, lo, hi);
}

}  // namespace boron::core
