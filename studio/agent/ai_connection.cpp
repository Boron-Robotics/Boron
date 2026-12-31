#include "studio/agent/ai_connection.h"

#include "core/environment_variables.h"
#include "core/text.h"

#include <cstdlib>

namespace boron::studio {

using agent::AiError;
using core::Say;
using core::Word;

std::unique_ptr<agent::Connector> MakeConnector() {
    if (const char* address = std::getenv(core::variables::kAiTestAddress); address && address[0]) {
        return std::make_unique<agent::Connector>(security::MemoryStore(), address);
    }
    return std::make_unique<agent::Connector>(security::SystemStore("Boron"));
}

const char* StorageName() {
#if defined(BORON_PLATFORM_MACOS)
    return Word("ai.connect.store.mac");
#elif defined(BORON_PLATFORM_WINDOWS)
    return Word("ai.connect.store.windows");
#else
    return Word("ai.connect.store.linux");
#endif
}

std::string ProblemText(const agent::Problem& problem, const agent::Provider* provider) {
    const std::string name = provider ? provider->name : "AI", company = provider ? provider->company : "";
    switch (problem.error) {
        case AiError::None: return {};
        case AiError::NotConnected: return Word("ai.problem.not_connected");
        case AiError::KeyLocked: return Say("ai.problem.key_locked", {{"store", StorageName()}});
        case AiError::WrongKey: return Say("ai.problem.wrong_key", {{"company", company}});
        case AiError::NotAllowed: return Say("ai.problem.not_allowed", {{"company", company}, {"why", problem.detail}});
        case AiError::NoCredit: return Say("ai.problem.no_credit", {{"company", company}});
        case AiError::TooManyRequests: return Say("ai.problem.too_many", {{"company", company}});
        case AiError::ModelNotFound: return Say("ai.problem.no_model", {{"name", name}});
        case AiError::TooLong: return Word("ai.problem.too_long");
        case AiError::Busy: return Say("ai.problem.busy", {{"name", name}});
        case AiError::Offline: return Say("ai.problem.offline", {{"company", company}});
        case AiError::TimedOut: return Say("ai.problem.timed_out", {{"name", name}});
        case AiError::NotSecure: return Say("ai.problem.not_secure", {{"company", company}});
        case AiError::Refused: return Say("ai.problem.refused", {{"name", name}});
        case AiError::CutShort: return Word("ai.problem.cut_short");
        case AiError::TooManySteps: return Say("ai.problem.too_many_steps", {{"name", name}});
        case AiError::Unreadable: return Say("ai.problem.unreadable", {{"name", name}});
        case AiError::Other: break;
    }
    return Say("ai.problem.other", {{"company", company}, {"why", problem.detail}});
}

}  // namespace boron::studio
