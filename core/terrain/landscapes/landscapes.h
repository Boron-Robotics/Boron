#pragma once

#include "core/terrain/landscape.h"

// One for each file in this folder, for the list in landscape.cpp.
namespace boron::core {

extern constinit const LandscapeSpec kFlatLand, kMeadowLand, kDesertLand, kRockyLand, kMountainsLand, kMoonLand;

}  // namespace boron::core
