#pragma once

#include "agent/tool.h"
#include "core/scene_ops.h"

#include <initializer_list>
#include <string>
#include <string_view>

// What the tools share: finding things by the names a person uses, and leaving alone what is locked.
namespace boron::agent {

// The id of what is called `name`, or `why` there is no such thing.
struct Found {
    std::string id, why;
    explicit operator bool() const { return why.empty(); }
};
Found FindThing(const core::ProjectData& p, std::string_view name);
// The same, and also "environment" and "project", for their settings.
Found FindWithSettings(const core::ProjectData& p, std::string_view name);

// "Main_Engine", "Environment"
std::string NameOf(const core::ProjectData& p, std::string_view id);
// "Thruster", "Goal Zone", "Part"
std::string KindOf(const core::ProjectData& p, std::string_view id);

// Why it may not be changed: it, something it is in, or its other side is locked. Empty = it may.
std::string LockedNote(const Workplace& at, std::string_view id);
// The same for everything in it, too: for what moves or removes that along.
std::string LockedInsideNote(const Workplace& at, std::string_view id);

// Call after every change to it: the other side of a mirrored pair follows.
void KeepPair(const Workplace& at, std::string_view id);

}  // namespace boron::agent
