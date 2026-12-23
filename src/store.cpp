#include "log.hpp"

namespace keelkv {

RecoveryError::RecoveryError(Report r)
    : std::runtime_error(std::string(r.state == State::incomplete
          ? "incomplete tail at byte " : "corrupt record at byte ")
          + std::to_string(r.valid_bytes)), report(r) {}

Report verify(const std::string& path) {
    return Log(path, Log::Mode::inspect).scan();
}

Report repair_tail(const std::string& path) {
    return Log(path, Log::Mode::update).repair();
}

Store::Store(const std::string& path, bool create)
    : log_(std::make_unique<Log>(path, create ? Log::Mode::create : Log::Mode::update)) {
    const auto report = log_->scan([this](auto key, auto value, bool deleted) {
        if (deleted) index_.erase(std::string(key));
        else index_.insert_or_assign(std::string(key), std::string(value));
    });
    if (report.state != State::clean) throw RecoveryError(report);
}

Store::~Store() = default;

void Store::check(const std::string& key) const {
    if (failed_) throw std::logic_error("previous write failed, reopen the store");
    if (key.empty() || key.size() > max_key) throw std::invalid_argument("invalid key size");
}

std::optional<std::string> Store::get(const std::string& key) const {
    check(key);
    const auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;
    return it->second;
}

void Store::put(const std::string& key, const std::string& value) {
    mutate(key, &value);
}

void Store::erase(const std::string& key) {
    mutate(key, nullptr);
}

void Store::mutate(const std::string& key, const std::string* value) {
    check(key);
    if (value && value->size() > max_value) throw std::invalid_argument("value too large");

    // A failed sync or index allocation leaves the outcome uncertain.
    // Only a fresh scan can determine which complete frames are visible.
    failed_ = true;
    log_->append(key, value);
    if (value) index_.insert_or_assign(key, *value);
    else index_.erase(key);
    failed_ = false;
}

} // namespace keelkv
