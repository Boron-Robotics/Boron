#include "agent/connector/connector.h"

#include "agent/connector/format_helpers.h"

#include <algorithm>
#include <array>
#include <exception>
#include <utility>

namespace boron::agent {

using namespace std::chrono_literals;
using internet::Failure;
using nlohmann::json;
using security::Kept;
using security::Secret;

namespace {

constexpr auto kModelsWithin = 20s;
constexpr auto kAnswerWithin = 5min;  // the larger ones think for a while
constexpr std::array kPauses = {1s, 3s};  // before asking someone busy again

AiError ErrorOf(Failure failure) {
    switch (failure) {
        case Failure::TimedOut: return AiError::TimedOut;
        case Failure::NotSecure: return AiError::NotSecure;
        case Failure::TooLarge: return AiError::Unreadable;
        case Failure::NotAllowed: return AiError::WrongKey;  // the addresses are ours, so a key with something odd in it
        default: return AiError::Offline;
    }
}

// One line that fits on the screen, and never the key.
std::string Tidy(std::string text, const std::string& key) {
    if (!key.empty()) for (size_t at; (at = text.find(key)) != std::string::npos;) text.replace(at, key.size(), "...");
    std::replace_if(text.begin(), text.end(), [](char c) { return c == '\n' || c == '\r' || c == '\t'; }, ' ');
    constexpr size_t kMost = 300;
    if (text.size() > kMost) {
        size_t end = kMost;
        while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) --end;  // not inside a letter
        text = text.substr(0, end) + "...";
    }
    return text;
}

json Parsed(const std::string& body) {
    json out = json::parse(body, nullptr, false);
    return out.is_discarded() ? json() : out;
}

Problem ProblemIn(const Provider& p, const internet::Reply& reply, const std::string& key) {
    if (reply.failure != Failure::None) return {ErrorOf(reply.failure)};
    if (reply.Ok()) return {};
    Problem out = p.format().ReadError(reply.status, Parsed(reply.body));
    out.detail = Tidy(out.detail.empty() ? "HTTP " + std::to_string(reply.status) : out.detail, key);
    return out;
}

std::string Trimmed(const std::string& s) {
    constexpr const char* kSpaces = " \t\r\n";
    const size_t from = s.find_first_not_of(kSpaces);
    return from == std::string::npos ? std::string() : s.substr(from, s.find_last_not_of(kSpaces) - from + 1);
}

// What was answered by someone else, or with another key, is only told in words: its details would not be accepted.
std::vector<Turn> Readable(std::span<const Turn> turns, const std::string& from) {
    std::vector<Turn> out;
    for (size_t i = 0; i < turns.size();) {
        size_t end = i + 1;
        while (end < turns.size() && turns[end].who != Turn::Who::User) ++end;
        const auto one = turns.subspan(i, end - i);
        if (std::all_of(one.begin(), one.end(), [&](const Turn& t) { return t.who != Turn::Who::Ai || t.from == from; })) {
            out.insert(out.end(), one.begin(), one.end());
        } else {
            out.push_back(one.front());
            const auto& last = one.back();
            out.push_back({.who = Turn::Who::Ai, .text = last.text.empty() ? "Done." : last.text});
        }
        i = end;
    }
    return out;
}

}  // namespace

std::optional<AiAnswer> Asking::Poll() {
    if (over_) return std::nullopt;
    const auto end = [&](AiAnswer answer) {
        over_ = true;
        call_.reset();
        return std::optional(std::move(answer));
    };
    if (!provider_) return end({.problem = {AiError::NotConnected}});
    if (key_.empty()) {
        const auto found = keys_.Read(provider_->id);
        if (!found) return std::nullopt;
        if (found->state != Secret::State::Found || found->value.empty()) return end({.problem = {found->state == Secret::State::Refused ? AiError::KeyLocked : AiError::NotConnected}});
        key_ = found->value;
    }
    if (!call_) {
        if (Clock::now() < again_at_) return std::nullopt;
        call_ = internet::Send(write_({address_, key_}));
    }
    const auto reply = call_->Poll();
    if (!reply) return std::nullopt;
    Problem problem = ProblemIn(*provider_, *reply, key_);
    if (problem.error == AiError::Busy && tries_ < static_cast<int>(kPauses.size())) {
        again_at_ = Clock::now() + kPauses[static_cast<size_t>(tries_++)];
        call_.reset();
        return std::nullopt;
    }
    if (problem) return end({.problem = std::move(problem)});
    AiAnswer answer;
    try {
        answer = provider_->format().ReadAnswer(Parsed(reply->body), tools_);
    } catch (const std::exception&) {  // a shape that nobody promised
        answer = {.problem = {AiError::Unreadable}};
    }
    answer.problem.detail = Tidy(answer.problem.detail, key_);
    if (!answer.problem && answer.turn.calls.empty() && answer.turn.text.empty()) answer.problem = {AiError::Unreadable};
    answer.turn.from = from_;
    return end(std::move(answer));
}

Connector::Connector(std::shared_ptr<security::SecretStore> keys, std::string address) : keys_(std::move(keys)), address_(std::move(address)) {
    // A key must never leave for an address that did not come with Boron.
    if (!address_.empty() && (address_.starts_with("https://") || !internet::IsAllowed({.url = address_}))) address_ = "http://127.0.0.1:1";
}

void Connector::Remember(Accounts accounts) {
    accounts_ = std::move(accounts);
    std::erase_if(accounts_.connected, [](const auto& a) { return !FindProvider(a.first); });
    if (!accounts_.connected.contains(accounts_.provider)) accounts_.provider = accounts_.connected.empty() ? "" : accounts_.connected.begin()->first;
}

const Provider* Connector::Current() const { return FindProvider(accounts_.provider); }

const Account* Connector::AccountOf(const Provider& p) const {
    const auto it = accounts_.connected.find(p.id);
    return it == accounts_.connected.end() ? nullptr : &it->second;
}

void Connector::Use(const Provider& p) {
    if (!AccountOf(p) || accounts_.provider == p.id) return;
    accounts_.provider = p.id;
    Changed();
}

void Connector::SetModel(const Provider& p, const Model& model) {
    const auto it = accounts_.connected.find(p.id);
    if (it == accounts_.connected.end() || it->second.model == model.id) return;
    it->second.model = model.id;
    it->second.model_name = model.name;
    Changed();
}

const std::vector<Model>& Connector::Models(const Provider& p) const {
    static const std::vector<Model> kNone;
    const auto it = models_.find(p.id);
    return it == models_.end() ? kNone : it->second;
}

void Connector::Connect(const Provider& p, std::string key) {
    ForgetProblem();
    key = Trimmed(key);
    if (key.empty()) return Fail(p, {AiError::WrongKey});
    check_ = Check{&p, std::move(key), true, std::nullopt};
}

void Connector::LoadModels(const Provider& p) {
    ForgetProblem();
    if (AccountOf(p)) check_ = Check{&p, {}, false, std::nullopt};
}

bool Connector::Disconnect(const Provider& p) {
    if (check_ && check_->provider == &p) check_.reset();
    ForgetProblem();
    if (!keys_.Remove(p.id)) {
        Fail(p, {AiError::KeyLocked});
        return false;
    }
    accounts_.connected.erase(p.id);
    models_.erase(p.id);
    ++connections_;
    if (accounts_.provider == p.id) accounts_.provider = accounts_.connected.empty() ? "" : accounts_.connected.begin()->first;
    Changed();
    return true;
}

void Connector::Fail(const Provider& p, Problem problem) {
    problem_ = std::move(problem);
    problem_of_ = &p;
    check_.reset();
}

void Connector::Update() {
    if (!check_) return;
    const Provider& p = *check_->provider;
    if (check_->key.empty()) {
        const auto found = keys_.Read(p.id);
        if (!found) return;
        if (found->state != Secret::State::Found || found->value.empty()) return Fail(p, {found->state == Secret::State::Refused ? AiError::KeyLocked : AiError::NotConnected});
        check_->key = found->value;
    }
    if (!check_->call) {
        auto request = p.format().AskForModels({AddressOf(p), check_->key});
        request.answer_within = kModelsWithin;
        check_->call = internet::Send(std::move(request));
    }
    if (const auto reply = check_->call->Poll()) Finish(*reply);
}

void Connector::Finish(const internet::Reply& reply) {
    const Check check = std::move(*check_);
    check_.reset();
    const Provider& p = *check.provider;
    if (Problem problem = ProblemIn(p, reply, check.key)) return Fail(p, std::move(problem));
    std::vector<Model> models;
    try {
        models = p.format().ReadModels(Parsed(reply.body));
    } catch (const std::exception&) {  // nothing is found then
    }
    if (models.empty()) return Fail(p, {AiError::Unreadable});
    if (check.is_new) {
        const Kept kept = keys_.Save(p.id, check.key);
        if (kept == Kept::No) return Fail(p, {AiError::KeyLocked});
        ++connections_;
        Account& a = accounts_.connected[p.id];
        // Four characters of a short text would be too much of it.
        a.key_end = check.key.size() >= 16 ? check.key.substr(check.key.size() - 4) : std::string();
        a.until_closed = kept == Kept::UntilClosed;
        accounts_.provider = p.id;
    }
    Account& a = accounts_.connected[p.id];
    const auto find = [&](std::string_view id) { return std::find_if(models.begin(), models.end(), [&](const Model& m) { return m.id == id; }); };
    auto chosen = find(a.model);
    for (const char* good : p.good_models) if (chosen == models.end()) chosen = find(good);
    if (chosen == models.end()) chosen = models.begin();
    a.model = chosen->id;
    a.model_name = chosen->name;
    models_[p.id] = std::move(models);
    Changed();
}

std::unique_ptr<Asking> Connector::Ask(std::span<const Turn> turns, std::span<const Tool> tools, std::string instructions) {
    auto out = std::make_unique<Asking>();
    const Provider* p = Current();
    const Account* account = p ? AccountOf(*p) : nullptr;
    if (!account) return out;
    out->provider_ = p;
    out->address_ = AddressOf(*p);
    out->from_ = std::string(p->id) + "/" + account->model + "/" + std::to_string(connections_);
    out->keys_ = keys_;
    out->tools_.assign(tools.begin(), tools.end());
    out->write_ = [p, model = account->model, instructions = std::move(instructions), turns = Readable(turns, out->from_), tools = out->tools_](const Server& at) {
        auto request = p->format().Ask(at, {.model = model, .instructions = instructions, .tools = tools, .turns = turns});
        request.answer_within = kAnswerWithin;
        return request;
    };
    return out;
}

}  // namespace boron::agent
