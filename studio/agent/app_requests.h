#pragma once

#include "mcp/door.h"
#include "studio/agent/change_book.h"
#include "studio/agent/conversation.h"

#include <string>

namespace boron::studio {

// Does what another app on this computer asks for. A change goes into the project at once, and into the chat with a button
// that takes it back. While a training runs nothing is changed, because nobody would see a suggestion there.
mcp::ToolReply RunForApp(const std::string& app, const agent::ToolCall& call, EditorAccess& project, ChangeBook& book, Conversation& talk);

}  // namespace boron::studio
