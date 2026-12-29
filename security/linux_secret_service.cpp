// The Secret Service of Linux, which GNOME Keyring and KWallet provide. Only built there. It is used through libsecret,
// which is looked for while Boron runs, because not every Linux has it. Without it secrets are kept until Boron closes.
#include "security/secret_store.h"

#include <dlfcn.h>

#include <type_traits>

namespace boron::security {

namespace {

// As in libsecret/secret-schema.h, whose shape is part of what it promises to keep.
struct Schema {
    const char* name;
    int flags;
    struct { const char* name; int type; } attributes[32];
    int reserved;
    void* reserved_pointers[7];
};
const Schema kSchema = {"io.github.boron-robotics.boron", 0, {{"owner", 0}, {"name", 0}, {nullptr, 0}}, 0, {}};

struct Library {
    int (*store)(const Schema*, const char* collection, const char* label, const char* secret, void* cancel, void** error, ...) = nullptr;
    char* (*lookup)(const Schema*, void* cancel, void** error, ...) = nullptr;
    int (*clear)(const Schema*, void* cancel, void** error, ...) = nullptr;
    void (*free_secret)(char*) = nullptr;
    void (*clear_error)(void**) = nullptr;
    bool ready = false;

    Library() {
        void* lib = dlopen("libsecret-1.so.0", RTLD_NOW | RTLD_LOCAL);  // stays open
        if (!lib) return;
        const auto find = [&](auto& function, const char* name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(dlsym(lib, name));
            return function != nullptr;
        };
        ready = find(store, "secret_password_store_sync") && find(lookup, "secret_password_lookup_sync") && find(clear, "secret_password_clear_sync") &&
                find(free_secret, "secret_password_free") && find(clear_error, "g_clear_error");
    }
};

class SecretService : public SecretStore {
public:
    explicit SecretService(std::string owner) : owner_(std::move(owner)) {}

    Kept Save(std::string_view name, std::string_view secret) override {
        const auto& lib = Lib();
        const std::string n(name), s(secret), label = owner_ + " (" + n + ")";
        if (lib.ready) {
            void* error = nullptr;
            const bool ok = lib.store(&kSchema, nullptr, label.c_str(), s.c_str(), nullptr, &error, "owner", owner_.c_str(), "name", n.c_str(), nullptr) && !error;
            if (error) lib.clear_error(&error);
            if (ok) {
                memory_->Remove(name);
                return Kept::Safely;
            }
        }
        return memory_->Save(name, secret);
    }

    Secret Read(std::string_view name) override {
        if (Secret here = memory_->Read(name); here.state == Secret::State::Found) return here;
        const auto& lib = Lib();
        if (!lib.ready) return {};
        const std::string n(name);
        void* error = nullptr;
        char* found = lib.lookup(&kSchema, nullptr, &error, "owner", owner_.c_str(), "name", n.c_str(), nullptr);
        if (error) {
            lib.clear_error(&error);
            return {.state = Secret::State::Refused};
        }
        if (!found) return {};
        Secret out{Secret::State::Found, found};
        lib.free_secret(found);
        return out;
    }

    bool Remove(std::string_view name) override {
        memory_->Remove(name);
        const auto& lib = Lib();
        if (!lib.ready) return true;
        const std::string n(name);
        void* error = nullptr;
        lib.clear(&kSchema, nullptr, &error, "owner", owner_.c_str(), "name", n.c_str(), nullptr);  // says no when there was nothing
        if (!error) return true;
        lib.clear_error(&error);
        return false;
    }

private:
    static const Library& Lib() {
        static const Library lib;
        return lib;
    }

    std::string owner_;
    std::shared_ptr<SecretStore> memory_ = MemoryStore();
};

}  // namespace

std::shared_ptr<SecretStore> SystemStore(std::string owner) { return std::make_shared<SecretService>(std::move(owner)); }

}  // namespace boron::security
