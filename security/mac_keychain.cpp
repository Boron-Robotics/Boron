// The Keychain of macOS. Only built there.
#include "security/secret_store.h"

#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>

namespace boron::security {

namespace {

// Released when it is gone.
template <typename T>
class Owned {
public:
    explicit Owned(T ref) : ref_(ref) {}
    ~Owned() { if (ref_) CFRelease(ref_); }
    Owned(const Owned&) = delete;
    Owned& operator=(const Owned&) = delete;
    T get() const { return ref_; }

private:
    T ref_;
};

CFStringRef Text(std::string_view s) {
    return CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(s.data()), static_cast<CFIndex>(s.size()), kCFStringEncodingUTF8, false);
}
CFDataRef Data(std::string_view s) { return CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(s.data()), static_cast<CFIndex>(s.size())); }

class Keychain : public SecretStore {
public:
    explicit Keychain(std::string owner) : owner_(std::move(owner)) {}

    Kept Save(std::string_view name, std::string_view secret) override {
        const Owned<CFDataRef> data(Data(secret));
        const Owned<CFMutableDictionaryRef> item(Item(name));
        CFDictionarySetValue(item.get(), kSecValueData, data.get());
        CFDictionarySetValue(item.get(), kSecAttrLabel, Owned<CFStringRef>(Text(owner_ + " (" + std::string(name) + ")")).get());
        OSStatus status = SecItemAdd(item.get(), nullptr);
        if (status == errSecDuplicateItem) {
            const Owned<CFMutableDictionaryRef> change(CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
            CFDictionarySetValue(change.get(), kSecValueData, data.get());
            const Owned<CFMutableDictionaryRef> old(Item(name));
            status = SecItemUpdate(old.get(), change.get());
        }
        return status == errSecSuccess ? Kept::Safely : Kept::No;
    }

    Secret Read(std::string_view name) override {
        const Owned<CFMutableDictionaryRef> item(Item(name));
        CFDictionarySetValue(item.get(), kSecReturnData, kCFBooleanTrue);
        CFDictionarySetValue(item.get(), kSecMatchLimit, kSecMatchLimitOne);
        CFTypeRef found = nullptr;
        const OSStatus status = SecItemCopyMatching(item.get(), &found);
        const Owned<CFTypeRef> data(found);
        if (status == errSecItemNotFound) return {};
        if (status != errSecSuccess || !found || CFGetTypeID(found) != CFDataGetTypeID()) return {.state = Secret::State::Refused};
        const auto bytes = static_cast<CFDataRef>(found);
        return {Secret::State::Found, std::string(reinterpret_cast<const char*>(CFDataGetBytePtr(bytes)), static_cast<size_t>(CFDataGetLength(bytes)))};
    }

    bool Remove(std::string_view name) override {
        const Owned<CFMutableDictionaryRef> item(Item(name));
        const OSStatus status = SecItemDelete(item.get());
        return status == errSecSuccess || status == errSecItemNotFound;
    }

private:
    CFMutableDictionaryRef Item(std::string_view name) const {
        CFMutableDictionaryRef item = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFDictionarySetValue(item, kSecClass, kSecClassGenericPassword);
        CFDictionarySetValue(item, kSecAttrService, Owned<CFStringRef>(Text(owner_)).get());
        CFDictionarySetValue(item, kSecAttrAccount, Owned<CFStringRef>(Text(name)).get());
        return item;
    }

    std::string owner_;
};

}  // namespace

std::shared_ptr<SecretStore> SystemStore(std::string owner) { return std::make_shared<Keychain>(std::move(owner)); }

}  // namespace boron::security
