#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

namespace keelkv {

enum class State { clean, incomplete, corrupt };
struct Report {
    State state = State::clean;
    std::uint64_t records = 0;
    std::uint64_t valid_bytes = 0;
    std::uint64_t total_bytes = 0;
};

class RecoveryError : public std::runtime_error {
public:
    explicit RecoveryError(Report report);
    const Report report;
};

// Both calls acquire an exclusive, non-blocking file lock.
// repair_tail returns the pre-repair report and never repairs a corrupt frame.
Report verify(const std::string& path);
Report repair_tail(const std::string& path);

class Log;

// Single-threaded. Reopen the store after any failure during persistence.
class Store {
public:
    static constexpr std::size_t max_key = 65536;
    static constexpr std::size_t max_value = 1048576;

    explicit Store(const std::string& path, bool create = true);
    ~Store();
    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;

    std::optional<std::string> get(const std::string& key) const;
    void put(const std::string& key, const std::string& value);
    void erase(const std::string& key);

private:
    void check(const std::string& key) const;
    void mutate(const std::string& key, const std::string* value);
    std::unique_ptr<Log> log_;
    std::map<std::string, std::string> index_;
    bool failed_ = false;
};

} // namespace keelkv
