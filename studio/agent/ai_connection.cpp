#include "studio/agent/ai_connection.h"

#include "core/environment_variables.h"
#include "core/text.h"

#include <cstdlib>

namespace boron::studio {

using agent::AiError;
using core::tr;

std::unique_ptr<agent::Connector> MakeConnector() {
    if (const char* address = std::getenv(core::variables::kAiTestAddress); address && address[0]) {
        return std::make_unique<agent::Connector>(security::MemoryStore(), address);
    }
    return std::make_unique<agent::Connector>(security::SystemStore("Boron"));
}

const char* StorageName() {
#if defined(BORON_PLATFORM_MACOS)
    return tr("ai.connect.store.mac");
#elif defined(BORON_PLATFORM_WINDOWS)
    return tr("ai.connect.store.windows");
#else
    return tr("ai.connect.store.linux");
#endif
}

std::string ProblemText(const agent::Problem& problem, const agent::Provider* provider) {
    const std::string name = provider ? provider->name : "AI", company = provider ? provider->company : "";
    switch (problem.error) {
        case AiError::None: return {};
        case AiError::NotConnected: return tr("ai.problem.not_connected");
        case AiError::KeyLocked: return tr("ai.problem.key_locked", {{"store", StorageName()}});
        case AiError::WrongKey: return tr("ai.problem.wrong_key", {{"company", company}});
        case AiError::NotAllowed: return tr("ai.problem.not_allowed", {{"company", company}, {"why", problem.detail}});
        case AiError::NoCredit: return tr("ai.problem.no_credit", {{"company", company}});
        case AiError::TooManyRequests: return tr("ai.problem.too_many", {{"company", company}});
        case AiError::ModelNotFound: return tr("ai.problem.no_model", {{"name", name}});
        case AiError::TooLong: return tr("ai.problem.too_long");
        case AiError::Busy: return tr("ai.problem.busy", {{"name", name}});
        case AiError::Offline: return tr("ai.problem.offline", {{"company", company}});
        case AiError::TimedOut: return tr("ai.problem.timed_out", {{"name", name}});
        case AiError::NotSecure: return tr("ai.problem.not_secure", {{"company", company}});
        case AiError::Refused: return tr("ai.problem.refused", {{"name", name}});
        case AiError::CutShort: return tr("ai.problem.cut_short");
        case AiError::TooManySteps: return tr("ai.problem.too_many_steps", {{"name", name}});
        case AiError::Unreadable: return tr("ai.problem.unreadable", {{"name", name}});
        case AiError::Other: break;
    }
    return tr("ai.problem.other", {{"company", company}, {"why", problem.detail}});
}

}  // namespace boron::studio
