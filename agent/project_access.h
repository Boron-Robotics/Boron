#pragma once

#include "core/scene_data.h"
#include "core/training.h"
#include "core/training_check.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace boron::agent {

// The only way from the tools to the open project. The studio has one of these for its editor.
class ProjectAccess {
public:
    virtual ~ProjectAccess() = default;
    virtual const core::ProjectData& Project() const = 0;
    // The same number for as long as the project stays the same, also when undo brings it back.
    virtual uint64_t Version() const = 0;
    // Takes over a changed project, as one step that undo takes back.
    virtual void Replace(core::ProjectData changed) = 0;

    // What the user locked. That, and everything inside it, is not to be changed.
    virtual const std::set<std::string>& Locked() const = 0;
    // Ids of what the user has selected.
    virtual std::vector<std::string> Selected() const = 0;
    // The other side of a mirrored pair follows across this plane: 0 = X, 1 = Y, 2 = Z.
    virtual int MirrorAxis() const = 0;
    // Moves a new sensor from the middle of its part to the outside.
    virtual void PutOnSurface(core::ProjectData& p, const std::string& sensor_id) const = 0;

    // Null when it was never trained.
    virtual const core::Training* LastTraining() const = 0;
    virtual std::vector<core::CheckNote> CheckTraining() = 0;
};

}  // namespace boron::agent
