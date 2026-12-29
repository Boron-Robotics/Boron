// The Credential Manager of Windows. Only built there.
#include "security/secret_store.h"

#include <windows.h>

#include <wincred.h>

namespace boron::security {

namespace {

std::wstring Wide(std::string_view s) {
    if (s.empty()) return {};
    std::wstring out(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), static_cast<int>(out.size()));
    return out;
}

class CredentialManager : public SecretStore {
public:
    explicit CredentialManager(std::string owner) : owner_(std::move(owner)) {}

    Kept Save(std::string_view name, std::string_view secret) override {
        if (secret.size() > CRED_MAX_CREDENTIAL_BLOB_SIZE) return Kept::No;
        std::wstring target = Target(name), user = Wide(name);
        std::string blob(secret);
        CREDENTIALW item{};
        item.Type = CRED_TYPE_GENERIC;
        item.TargetName = target.data();
        item.UserName = user.data();
        item.CredentialBlob = reinterpret_cast<LPBYTE>(blob.data());
        item.CredentialBlobSize = static_cast<DWORD>(blob.size());
        item.Persist = CRED_PERSIST_LOCAL_MACHINE;  // this user on this computer
        return CredWriteW(&item, 0) ? Kept::Safely : Kept::No;
    }

    Secret Read(std::string_view name) override {
        PCREDENTIALW found = nullptr;
        if (!CredReadW(Target(name).c_str(), CRED_TYPE_GENERIC, 0, &found)) {
            return {.state = GetLastError() == ERROR_NOT_FOUND ? Secret::State::None : Secret::State::Refused};
        }
        Secret out{Secret::State::Found, std::string(reinterpret_cast<const char*>(found->CredentialBlob), found->CredentialBlobSize)};
        CredFree(found);
        return out;
    }

    bool Remove(std::string_view name) override {
        return CredDeleteW(Target(name).c_str(), CRED_TYPE_GENERIC, 0) || GetLastError() == ERROR_NOT_FOUND;
    }

private:
    std::wstring Target(std::string_view name) const { return Wide(owner_ + "/" + std::string(name)); }

    std::string owner_;
};

}  // namespace

std::shared_ptr<SecretStore> SystemStore(std::string owner) { return std::make_shared<CredentialManager>(std::move(owner)); }

}  // namespace boron::security
