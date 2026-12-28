#pragma once

#include "core/components/shapes.h"
#include "studio/ui/components.h"

#include <span>

// What the studio shows of every shape of a 3D object. Its mesh is in studio/view/mesh.h.
namespace boron::studio {

struct ShapeLook {
    core::ProxyShape shape;
    ui::AssetIcon icon;
    const char* asset = nullptr;  // its name in the Content Browser. Null when it is only in the list of shapes
    const char* menu = nullptr;   // the key of its text in the menu that adds one
};

const ShapeLook& LookOf(core::ProxyShape shape);
// In the order of ProxyShape.
std::span<const ShapeLook* const> AllShapeLooks();

}  // namespace boron::studio
