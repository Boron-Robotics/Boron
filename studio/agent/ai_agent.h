#pragma once

#include "agent/loop.h"
#include "studio/agent/change_book.h"

#include <memory>

namespace boron::studio {

// The AI that the user connected. It is asked in agent/loop.h; this puts its answers into the chat and its changes into
// the project.
class AiAgent : public Agent {
public:
    AiAgent(EditorAccess& project, std::shared_ptr<ChangeBook> book, agent::Connector& connector)
        : project_(project), book_(std::move(book)), connector_(connector), loop_(connector, project) {}

    void Ask(const std::string& question, const AgentView& view) override;
    std::optional<AgentAnswer> Poll(float seconds) override;
    void Stop() override { loop_.Stop(); }
    std::string Set(const AgentChanges& changes, bool in_project) override { return book_->Set(changes, in_project); }
    void Look(AgentChanges& changes) const override { book_->Look(changes); }
    void Forget() override { loop_.Forget(); }
    std::string Doing() const override;
    AgentIdentity Who() const override;
    bool CanAnswer(const std::string&) const override { return connector_.Current() != nullptr; }

private:
    EditorAccess& project_;
    std::shared_ptr<ChangeBook> book_;
    agent::Connector& connector_;
    agent::Loop loop_;
};

}  // namespace boron::studio
