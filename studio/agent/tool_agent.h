#pragma once

#include "studio/agent/change_book.h"

#include <memory>

namespace boron::studio {

// Runs the tools that the user types, such as /scene.add kind=piston on=Body, and leaves every other question to
// someone else. They work without an AI.
class ToolAgent : public Agent {
public:
    // Both keep their changes in the same book.
    ToolAgent(EditorAccess& project, std::shared_ptr<ChangeBook> book, std::unique_ptr<Agent> other)
        : project_(project), book_(std::move(book)), other_(std::move(other)) {}

    void Ask(const std::string& question, const AgentView& view) override;
    std::optional<AgentAnswer> Poll(float seconds) override;
    void Stop() override;
    std::string Set(const AgentChanges& changes, bool in_project) override { return book_->Set(changes, in_project); }
    void Look(AgentChanges& changes) const override { book_->Look(changes); }
    void Forget() override;
    std::string Doing() const override { return other_->Doing(); }
    AgentIdentity Who() const override { return other_->Who(); }
    bool CanAnswer(const std::string& question) const override;

private:
    EditorAccess& project_;
    std::shared_ptr<ChangeBook> book_;
    std::unique_ptr<Agent> other_;
    std::optional<AgentAnswer> answer_;
};

}  // namespace boron::studio
