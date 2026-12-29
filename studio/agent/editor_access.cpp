#include "studio/agent/editor_access.h"

#include "studio/view/mounts.h"

namespace boron::studio {

void EditorAccess::PutOnSurface(core::ProjectData& p, const std::string& sensor_id) const { StartOnSurface(p, sensor_id); }

const core::Training* EditorAccess::LastTraining() const {
    const auto& training = training_();
    return training ? &*training : nullptr;
}

bool EditorAccess::GoBackTo(uint64_t version) {
    editor_.TickHistory(false);
    if (!CanGoBackTo(version)) return false;
    editor_.Undo();
    return true;
}

bool EditorAccess::GoForwardTo(uint64_t version) {
    editor_.TickHistory(false);
    if (!version || editor_.RedoVersion() != version) return false;
    editor_.Redo();
    return true;
}

}  // namespace boron::studio
