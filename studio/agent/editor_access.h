#pragma once

#include "agent/project_access.h"
#include "studio/editor.h"

#include <functional>
#include <optional>

namespace boron::studio {

// Lets the tools of an AI work on the project that is open in the editor.
class EditorAccess : public agent::ProjectAccess {
public:
    EditorAccess(Editor& editor, std::function<const std::optional<core::Training>&()> training, std::function<std::vector<core::CheckNote>()> check)
        : editor_(editor), training_(std::move(training)), check_(std::move(check)) {}

    const core::ProjectData& Project() const override { return editor_.project; }
    uint64_t Version() const override { return editor_.Version(); }
    void Replace(core::ProjectData changed) override { editor_.Replace(std::move(changed)); }
    const std::set<std::string>& Locked() const override { return editor_.locked; }
    std::vector<std::string> Selected() const override { return editor_.Selection(); }
    int MirrorAxis() const override { return editor_.mirror_axis < 0 ? 1 : editor_.mirror_axis; }
    void PutOnSurface(core::ProjectData& p, const std::string& sensor_id) const override;
    const core::Training* LastTraining() const override;
    std::vector<core::CheckNote> CheckTraining() override { return check_(); }

    // While one goes on, changes are only suggested: it would not notice them, and the user should decide.
    bool IsTraining() const { return LastTraining() && LastTraining()->Active(); }
    // Goes one step back or forward, but only if that leads to this version. Returns whether it did.
    bool GoBackTo(uint64_t version);
    bool GoForwardTo(uint64_t version);
    bool CanGoBackTo(uint64_t version) const { return version && editor_.UndoVersion() == version; }

private:
    Editor& editor_;
    std::function<const std::optional<core::Training>&()> training_;
    std::function<std::vector<core::CheckNote>()> check_;
};

}  // namespace boron::studio
