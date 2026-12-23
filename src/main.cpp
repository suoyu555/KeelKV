#include "keelkv/store.hpp"
#include <iostream>
#include <string_view>

namespace {
int code(keelkv::State state) {
    if (state == keelkv::State::incomplete) return 3;
    if (state == keelkv::State::corrupt) return 4;
    return 0;
}
void show(const keelkv::Report& r) {
    const auto status = r.state == keelkv::State::clean ? "clean" :
                        r.state == keelkv::State::incomplete ? "incomplete" : "corrupt";
    std::cout << "state=" << status << " records=" << r.records
              << " valid_bytes=" << r.valid_bytes
              << " tail_bytes=" << r.total_bytes - r.valid_bytes << '\n';
}
}

int main(int argc, char** argv) try {
    const std::string_view cmd = argc > 2 ? argv[1] : "";
    if (cmd == "verify" && argc == 3) {
        const auto r = keelkv::verify(argv[2]);
        show(r);
        return code(r.state);
    }
    if (cmd == "repair-tail" && argc == 3) {
        const auto r = keelkv::repair_tail(argv[2]);
        std::cout << "removed_bytes=" << r.total_bytes - r.valid_bytes << '\n';
        return 0;
    }
    if (cmd == "put" && argc == 5) {
        keelkv::Store(argv[2]).put(argv[3], argv[4]);
    } else if (cmd == "del" && argc == 4) {
        keelkv::Store(argv[2], false).erase(argv[3]);
    } else if (cmd == "get" && argc == 4) {
        const auto value = keelkv::Store(argv[2], false).get(argv[3]);
        if (!value) return 2;
        std::cout << *value << '\n';
        return 0;
    } else {
        std::cerr << "usage: keelkv put FILE KEY VALUE | get FILE KEY | del FILE KEY\n"
                     "       keelkv verify FILE | repair-tail FILE\n";
        return 1;
    }
    std::cout << "OK\n";
    return 0;
} catch (const keelkv::RecoveryError& e) {
    std::cerr << e.what() << '\n';
    return code(e.report.state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
