#include "studio/components/assets.h"

#include "studio/components/content_folders.h"
#include "studio/components/engine_looks.h"
#include "studio/components/sensor_looks.h"
#include "studio/components/shape_looks.h"
#include "studio/components/trigger_looks.h"

namespace boron::studio {

using namespace ui;
using core::EntityKind;
using core::ProxyShape;

const std::vector<BuiltinAsset>& BuiltinAssets() {
    static const std::vector<BuiltinAsset> kAssets = [] {
        std::vector<BuiltinAsset> out;
        const auto sub = [](auto kind) { return static_cast<int>(kind); };
        for (const ProxyShape shape : {ProxyShape::Cylinder, ProxyShape::Box, ProxyShape::Sphere, ProxyShape::Capsule}) {
            const ShapeLook& look = LookOf(shape);
            if (look.asset) out.push_back({look.asset, "entity.environment", content_folder::kEnvironment, look.icon, tokens::Success, EntityKind::Obstacle, sub(shape), look.menu});
        }
        for (const auto* look : AllTriggerLooks()) {
            out.push_back({look->asset, "entity.trigger", content_folder::kTriggers, look->icon, look->color, EntityKind::Trigger, sub(look->kind), core::SpecOf(look->kind).name});
        }
        out.push_back({"Container", "entity.container", content_folder::kRoot, AssetIcon::Container, tokens::TextPrimary, EntityKind::Container, 0, "entity.container"});
        for (const auto* look : AllEngineLooks()) {
            out.push_back({look->asset, "entity.engine", content_folder::kEngines, look->icon, tokens::NodeEnginePin, EntityKind::Engine, sub(look->kind), core::SpecOf(look->kind).name});
        }
        for (const auto* look : AllSensorLooks()) {
            out.push_back({look->asset, "entity.sensor", content_folder::kSensors, look->icon, tokens::NodeInputsPin, EntityKind::Sensor, sub(look->kind), look->menu});
        }
        out.push_back({"Robot", "entity.robot", content_folder::kRoot, AssetIcon::Robot, tokens::AccentHover, EntityKind::Robot, 0, "entity.robot"});
        return out;
    }();
    return kAssets;
}

AssetIcon EntityIcon(EntityKind kind, int sub) {
    switch (kind) {
        case EntityKind::Engine: return LookOf(static_cast<core::EngineKind>(sub)).icon;
        case EntityKind::Sensor: return LookOf(static_cast<core::SensorKind>(sub)).icon;
        case EntityKind::Trigger: return LookOf(static_cast<core::TriggerKind>(sub)).icon;
        case EntityKind::Obstacle: return LookOf(static_cast<ProxyShape>(sub)).icon;
        case EntityKind::Container: return AssetIcon::Container;
        case EntityKind::Robot: return AssetIcon::Robot;
        case EntityKind::Part: break;
    }
    return AssetIcon::Box;
}

}  // namespace boron::studio
