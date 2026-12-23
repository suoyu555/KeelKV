#pragma once
#include "keelkv/store.hpp"
#include <functional>
#include <string_view>

namespace keelkv {

class Log {
public:
    enum class Mode { inspect, update, create };
    using Visitor = std::function<void(std::string_view, std::string_view, bool deleted)>;

    Log(const std::string& path, Mode mode);
    ~Log();
    Log(const Log&) = delete;
    Log& operator=(const Log&) = delete;

    Report scan(const Visitor& visit = {}) const;
    void append(const std::string& key, const std::string* value);
    Report repair();
private:
    int fd_;
};

} // namespace keelkv
