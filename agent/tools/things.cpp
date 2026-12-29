#include "agent/tools/things.h"

#include "core/components/engine_kinds.h"
#include "core/components/sensor_kinds.h"
#include "core/components/shapes.h"
#include "core/components/trigger_kinds.h"
#include "core/settings/names.h"
#include "core/settings/setting.h"
#include "core/text.h"

namespace boron::agent {

using core::EntityKind;
using core::Say;
using core::Word;

namespace {

std::vector<std::string> AllIds(const core::ProjectData& p) {
    std::vector<std::string> out;
    const auto add = [&](const auto& items) { for (const auto& e : items) out.push_back(e.id); };
    add(p.containers);
    add(p.triggers);
    add(p.obstacles);
    add(p.parts);
    add(p.engines);
    add(p.sensors);
    if (p.has_robot) out.emplace_back(core::kRobotId);
    return out;
}

}  // namespace

Found FindThing(const core::ProjectData& p, std::string_view name) {
    const auto ids = AllIds(p);
    // An id, then exactly this name, then one that means the same.
    for (const auto& id : ids) if (id == name) return {id, {}};
    for (const bool exact : {true, false}) {
        std::vector<std::string> found;
        for (const auto& id : ids) if (exact ? NameOf(p, id) == name : core::SameName(NameOf(p, id), name)) found.push_back(id);
        if (found.size() == 1) return {found.front(), {}};
        if (found.size() > 1) return {{}, Say("ai_tool.item.several", {{"count", found.size()}, {"name", std::string(name)}, {"ids", Join(found)}})};
    }
    if (p.has_robot && core::SameName(name, "robot")) return {core::kRobotId, {}};
    return {{}, Say("ai_tool.item.none", {{"name", std::string(name)}})};
}

Found FindWithSettings(const core::ProjectData& p, std::string_view name) {
    Found found = FindThing(p, name);
    if (found) return found;
    if (core::SameName(name, "environment") || name == core::kEnvironmentSettings) return {std::string(core::kEnvironmentSettings), {}};
    if (core::SameName(name, "project") || name == core::kProjectSettings) return {std::string(core::kProjectSettings), {}};
    return found;
}

std::string NameOf(const core::ProjectData& p, std::string_view id) {
    if (id.empty() || id == core::kEnvironmentSettings) return Word("entity.environment");
    if (id == core::kProjectSettings) return Word("status.project");
    const auto ref = core::FindEntity(p, id);
    return ref ? core::EntityName(p, *ref) : std::string(id);
}

std::string KindOf(const core::ProjectData& p, std::string_view id) {
    const auto ref = core::FindEntity(p, id);
    if (!ref) return {};
    switch (ref->kind) {
        case EntityKind::Container: return Word("entity.container");
        case EntityKind::Trigger: return Word(core::SpecOf(p.triggers[ref->index].kind).name);
        case EntityKind::Obstacle: return Word("entity.object");
        case EntityKind::Robot: return Word("entity.robot");
        case EntityKind::Part: return Word("entity.part");
        case EntityKind::Engine: return Word(core::SpecOf(p.engines[ref->index].kind).name);
        case EntityKind::Sensor: return Word(core::SpecOf(p.sensors[ref->index].kind).name);
    }
    return {};
}

std::string LockedNote(const Workplace& at, std::string_view id) {
    const auto& p = at.project;
    for (std::string up(id); !up.empty(); up = core::ParentOf(p, up)) {
        if (at.around.Locked().contains(up)) return Say("ai_tool.item.locked", {{"name", NameOf(p, up)}});
    }
    if (const std::string partner = core::PartnerOf(p, id); !partner.empty()) {
        for (std::string up = partner; !up.empty(); up = core::ParentOf(p, up)) {
            if (at.around.Locked().contains(up)) return Say("ai_tool.item.partner_locked", {{"name", NameOf(p, id)}, {"partner", NameOf(p, partner)}});
        }
    }
    return {};
}

std::string LockedInsideNote(const Workplace& at, std::string_view id) {
    if (std::string why = LockedNote(at, id); !why.empty()) return why;
    for (const auto& locked : at.around.Locked()) {
        if (core::FindEntity(at.project, locked) && core::IsWithin(at.project, locked, id)) return Say("ai_tool.item.locked", {{"name", NameOf(at.project, locked)}});
    }
    return {};
}

void KeepPair(const Workplace& at, std::string_view id) { core::SyncPartner(at.project, id, at.around.MirrorAxis()); }

}  // namespace boron::agent
