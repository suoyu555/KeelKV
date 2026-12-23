#include "keelkv/store.hpp"

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <random>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

using keelkv::Store;
using keelkv::State;

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

template<class Error, class F>
void expect(F action) {
    try { action(); }
    catch (const Error&) { return; }
    throw std::runtime_error("missing expected exception");
}

void limits_test(const std::string& p) {
    const std::string key(Store::max_key, 'k');
    const std::string value(Store::max_value, 'v');
    using namespace std::string_literals;
    {
        Store s(p);
        expect<std::invalid_argument>([&] { s.put("", "x"); });
        expect<std::invalid_argument>([&] { s.put(key + "!", "x"); });
        expect<std::invalid_argument>([&] { s.put(key, value + "!"); });
        s.put(key, value);
        s.put("a\0b"s, "\0\xff"s);
        s.put("a", "");
        s.erase("missing");
    }
    CHECK(keelkv::verify(p).records == 4);
    Store s(p, false);
    CHECK(s.get(key) == value);
    CHECK(s.get("a\0b"s) == "\0\xff"s);
    CHECK(s.get("a") == "");
    CHECK(!s.get("missing"));
    std::cout << "PASS input limits, binary data, missing vs empty\n";
}

void model_test(const std::string& p) {
    std::mt19937 rng(73);
    std::optional<std::string> expected[17];
    for (int round = 0; round < 20; ++round) {
        Store s(p);
        for (int i = 0; i < 17; ++i) CHECK(s.get(std::to_string(i)) == expected[i]);
        for (int op = 0; op < 25; ++op) {
            const auto i = rng() % 17;
            const auto k = std::to_string(i);
            if (rng() % 3 == 0) {
                s.erase(k);
                expected[i].reset();
            } else {
                expected[i] = std::to_string(rng());
                s.put(k, *expected[i]);
            }
            CHECK(s.get(k) == expected[i]);
        }
    }
    CHECK(keelkv::verify(p).records == 500);
    Store s(p, false);
    for (int i = 0; i < 17; ++i) CHECK(s.get(std::to_string(i)) == expected[i]);
    std::cout << "PASS 500 model operations with 20 reopens (seed 73)\n";
}

void crash_test(const std::string& p) {
    const auto child = ::fork();
    CHECK(child >= 0);
    if (child == 0) {
        try {
            Store s(p);
            s.put("x", "old");
            s.put("x", "acknowledged");
            // Kill only this isolated test process, without invoking destructors.
            ::raise(SIGKILL);
        } catch (...) {}
        ::_exit(5);
    }
    int status = 0;
    CHECK(::waitpid(child, &status, 0) == child);
    CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL);
    CHECK(Store(p, false).get("x") == "acknowledged");
    std::cout << "PASS reopen after SIGKILL immediately following put\n";
}

void short_write_test(const std::string& p) {
    Store(p).put("x", "old");
    const auto before = keelkv::verify(p).valid_bytes;
    const auto child = ::fork();
    CHECK(child >= 0);
    if (child == 0) {
        try {
            Store s(p, false);
            ::signal(SIGXFSZ, SIG_IGN);
            const rlimit limit{before + 7, before + 7};
            CHECK(::setrlimit(RLIMIT_FSIZE, &limit) == 0);
            try {
                s.put("x", "new");
                ::_exit(6);
            } catch (const std::system_error& e) {
                CHECK(e.code().value() == EFBIG);
            }
            expect<std::logic_error>([&] { s.get("x"); });
            expect<std::logic_error>([&] { s.put("x", "retry"); });
            ::_exit(0);
        } catch (...) { ::_exit(7); }
    }
    int status = 0;
    CHECK(::waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(keelkv::verify(p).state == State::incomplete);
    CHECK(keelkv::verify(p).total_bytes == before + 7);
    expect<keelkv::RecoveryError>([&] { Store s(p, false); });
    CHECK(keelkv::repair_tail(p).valid_bytes == before);
    CHECK(Store(p, false).get("x") == "old");
    std::cout << "PASS real short write, EFBIG, disabled handle, explicit repair\n";
}

int main() try {
    char dir[] = "/tmp/keelkv-test-XXXXXX";
    CHECK(::mkdtemp(dir) != nullptr);
    const std::string root(dir);
    try {
        limits_test(root + "/limits");
        model_test(root + "/model");
        crash_test(root + "/crash");
        short_write_test(root + "/short");
    } catch (...) {
        std::filesystem::remove_all(root);
        throw;
    }
    std::filesystem::remove_all(root);
} catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << '\n';
    return 1;
}
