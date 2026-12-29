#pragma once

#include "agent/connector/connector.h"

#include <memory>
#include <string>

namespace boron::studio {

// The connector that the studio uses, with the password storage of this system. With BORON_AI_TEST_ADDRESS, which has to
// be on this computer, it talks to that instead and never touches the storage: for tests.
std::unique_ptr<agent::Connector> MakeConnector();

// What went wrong and what to do about it, in words. `provider` may be null.
std::string ProblemText(const agent::Problem& problem, const agent::Provider* provider);
// Where this system keeps keys, as it calls it.
const char* StorageName();

}  // namespace boron::studio
