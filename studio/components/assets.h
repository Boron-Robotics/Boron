#pragma once

#include "core/scene_ops.h"
#include "studio/ui/components.h"

#include <vector>

// Everything that Boron itself offers in the Content Browser. The components come from their own looks, so a new kind of
// sensor, engine, trigger or shape is in here by itself.
namespace boron::studio {

inline constexpr const char* kContentRoot = "Content";

struct BuiltinAsset {
    const char* name;
    const char* type;       // the key of its text
    const char* folder;
    ui::AssetIcon icon;
    ImVec4 color;
    core::EntityKind entity;
    int sub;                // its shape or its own kind, as a number
    const char* menu_name;  // the key of its text
};
const std::vector<BuiltinAsset>& BuiltinAssets();

// The icon of an entity of this kind. `sub` is as above.
ui::AssetIcon EntityIcon(core::EntityKind kind, int sub = 0);

}  // namespace boron::studio
