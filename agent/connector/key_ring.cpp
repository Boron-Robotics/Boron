#include "agent/connector/key_ring.h"

#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace boron::agent {

using security::Secret;

struct KeyRing::State {
    std::shared_ptr<security::SecretStore> store;
    std::mutex lock;
    std::map<std::string, Secret> read;
    std::set<std::string> reading;
};

KeyRing::KeyRing(std::shared_ptr<security::SecretStore> store) : state_(std::make_shared<State>()) { state_->store = std::move(store); }

std::optional<Secret> KeyRing::Read(const std::string& id) {
    const std::scoped_lock hold(state_->lock);
    if (const auto it = state_->read.find(id); it != state_->read.end()) {
        Secret out = it->second;
        if (out.state != Secret::State::Found) state_->read.erase(it);  // it may work the next time
        return out;
    }
    if (state_->reading.insert(id).second) {
        // Nobody waits for it, because the question of the system can stay open for as long as the user likes.
        std::thread([state = state_, id] {
            Secret found = state->store->Read(id);
            const std::scoped_lock done(state->lock);
            if (state->reading.erase(id)) state->read[id] = std::move(found);  // unless it was replaced since
        }).detach();
    }
    return std::nullopt;
}

security::Kept KeyRing::Save(const std::string& id, const std::string& key) {
    const auto kept = state_->store->Save(id, key);
    if (kept == security::Kept::No) return kept;
    const std::scoped_lock hold(state_->lock);
    state_->reading.erase(id);
    state_->read[id] = {Secret::State::Found, key};
    return kept;
}

bool KeyRing::Remove(const std::string& id) {
    const bool ok = state_->store->Remove(id);
    const std::scoped_lock hold(state_->lock);
    state_->reading.erase(id);
    state_->read.erase(id);
    return ok;
}

}  // namespace boron::agent
