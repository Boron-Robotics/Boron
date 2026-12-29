#include "security/secret_store.h"

#include <map>
#include <mutex>

namespace boron::security {

namespace {

class Memory : public SecretStore {
public:
    Kept Save(std::string_view name, std::string_view secret) override {
        const std::scoped_lock hold(lock_);
        secrets_.insert_or_assign(std::string(name), std::string(secret));
        return Kept::UntilClosed;
    }
    Secret Read(std::string_view name) override {
        const std::scoped_lock hold(lock_);
        const auto it = secrets_.find(name);
        return it == secrets_.end() ? Secret{} : Secret{Secret::State::Found, it->second};
    }
    bool Remove(std::string_view name) override {
        const std::scoped_lock hold(lock_);
        if (const auto it = secrets_.find(name); it != secrets_.end()) secrets_.erase(it);
        return true;
    }

private:
    std::mutex lock_;
    std::map<std::string, std::string, std::less<>> secrets_;
};

}  // namespace

std::shared_ptr<SecretStore> MemoryStore() { return std::make_shared<Memory>(); }

}  // namespace boron::security
