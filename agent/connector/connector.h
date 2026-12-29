#pragma once

#include "agent/connector/key_ring.h"
#include "agent/connector/providers.h"
#include "internet/client.h"

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace boron::agent {

// What is remembered of the connections. Never the keys.
struct Account {
    std::string model;       // its id
    std::string model_name;
    std::string key_end;     // the last characters, to recognise it by
    bool until_closed = false;  // the system could not keep the key

    bool operator==(const Account&) const = default;
};
struct Accounts {
    std::string provider;                      // the one that answers, or empty
    std::map<std::string, Account> connected;  // by the id of the provider

    bool operator==(const Accounts&) const = default;
};

// One question on its way to a provider. Destroying it cancels it.
class Asking {
public:
    // The answer, once. Call it every frame.
    std::optional<AiAnswer> Poll();

private:
    friend class Connector;
    using Clock = std::chrono::steady_clock;

    const Provider* provider_ = nullptr;
    std::string address_, from_;
    KeyRing keys_{nullptr};
    std::vector<Tool> tools_;
    std::function<internet::Request(const Server&)> write_;
    std::string key_;
    std::optional<internet::Call> call_;
    Clock::time_point again_at_{};
    int tries_ = 0;
    bool over_ = false;
};

// The connection to an AI. Nothing stays open: every question is one request, with the key of the provider that was chosen.
class Connector {
public:
    // `address` is used instead of those of the providers, and has to be on this computer. For tests.
    Connector(std::shared_ptr<security::SecretStore> keys, std::string address = {});

    // Called after everything that changes the accounts.
    void OnChange(std::function<void()> changed) { changed_ = std::move(changed); }
    void Remember(Accounts accounts);  // from the last time
    const Accounts& Known() const noexcept { return accounts_; }

    // Who answers now. Null when nobody is connected.
    const Provider* Current() const;
    const Account* AccountOf(const Provider& p) const;
    void Use(const Provider& p);
    void SetModel(const Provider& p, const Model& model);

    // Asks for the models with this key, which shows whether it works, and keeps it if it does.
    void Connect(const Provider& p, std::string key);
    // The same with the key that is kept, for the list.
    void LoadModels(const Provider& p);
    bool Disconnect(const Provider& p);
    const std::vector<Model>& Models(const Provider& p) const;

    void Update();                                    // every frame, for the two above
    const Provider* Busy() const noexcept { return check_ ? check_->provider : nullptr; }
    void StopChecking() { check_.reset(); }
    // Of the last Connect or LoadModels, until the next one.
    const Problem& LastProblem() const noexcept { return problem_; }
    const Provider* ProblemOf() const noexcept { return problem_of_; }
    void ForgetProblem() { problem_ = {}, problem_of_ = nullptr; }

    std::unique_ptr<Asking> Ask(std::span<const Turn> turns, std::span<const Tool> tools, std::string instructions);

private:
    struct Check {
        const Provider* provider;
        std::string key;    // empty until the kept one was read
        bool is_new;
        std::optional<internet::Call> call;
    };
    std::string AddressOf(const Provider& p) const { return address_.empty() ? p.address : address_; }
    void Changed() const { if (changed_) changed_(); }
    void Finish(const internet::Reply& reply);
    void Fail(const Provider& p, Problem problem);

    KeyRing keys_;
    std::string address_;
    Accounts accounts_;
    std::map<std::string, std::vector<Model>, std::less<>> models_;
    std::function<void()> changed_;
    std::optional<Check> check_;
    Problem problem_;
    const Provider* problem_of_ = nullptr;
    int connections_ = 0;  // changes with every key
};

}  // namespace boron::agent
