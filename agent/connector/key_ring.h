#pragma once

#include "security/secret_store.h"

#include <memory>
#include <optional>
#include <string>

namespace boron::agent {

// The keys of the providers. Reading one can take as long as the system asks the user, so that happens in the background,
// and once: after that it stays in memory until Boron closes.
class KeyRing {
public:
    explicit KeyRing(std::shared_ptr<security::SecretStore> store);

    // The key, once it is there. Call it every frame until then.
    std::optional<security::Secret> Read(const std::string& id);
    security::Kept Save(const std::string& id, const std::string& key);
    bool Remove(const std::string& id);

private:
    struct State;
    std::shared_ptr<State> state_;
};

}  // namespace boron::agent
