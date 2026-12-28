#pragma once

#include "studio/view/tools.h"

namespace boron::studio {

// Shapes the ground with the brush of the Terrain panel. It knows none of them by name.
std::unique_ptr<ViewTool> MakeTerrainTool();

}  // namespace boron::studio
