#pragma once

#include "core/terrain/brush.h"

// One for each file in this folder, for the list in brush.cpp.
namespace boron::core {

extern constinit const BrushSpec kRaiseBrush, kSmoothBrush, kFlattenBrush, kRoughenBrush, kRampBrush, kStampBrush;

}  // namespace boron::core
