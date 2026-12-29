#pragma once

#include "core/training.h"
#include "studio/agent/agent.h"
#include "studio/editor.h"

#include <optional>

namespace boron::studio {

AgentScreen ScreenOf(const Editor& ed);
// What the open screen shows, in a few words.
AgentView LookAtScreen(const Editor& ed, const std::optional<core::Training>& training);

}  // namespace boron::studio
