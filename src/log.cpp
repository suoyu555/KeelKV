#include "log.hpp"
#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>

namespace keelkv {
namespace {
constexpr std::string_view magic = "AX01";
constexpr std::size_t header_size = 20;
constexpr std::uint32_t tombstone = 0xffffffffu;

[[noreturn]] void io_error(const char* operation) {
    throw std::system_error(errno, std::generic_category(), operation);
}

void sync_file(int fd) {
    while (::fsync(fd) < 0) {
        if (errno != EINTR) io_error("fsync");
    }
}

void sync_parent(const std::string& path) {
    const auto pos = path.rfind('/');
    const auto dir = pos == std::string::npos ? "." : path.substr(0, pos + 1);
    const int fd = ::open(dir.c_str(), O_DIRECTORY | O_RDONLY | O_CLOEXEC);
    if (fd < 0) io_error("open parent");
    try {
        sync_file(fd);
    } catch (...) {
        ::close(fd);
        throw;
    }
    ::close(fd);
}

std::uint32_t crc32(std::string_view bytes) {
    std::uint32_t crc = 0xffffffffu;
    for (unsigned char byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

void encode32(std::string& out, std::uint32_t x) {
    for (int shift = 0; shift < 32; shift += 8)
        out.push_back(static_cast<char>((x >> shift) & 0xffu));
}

std::uint32_t decode32(std::string_view s, std::size_t pos) {
    std::uint32_t x = 0;
    for (int i = 0; i < 4; ++i) {
        const auto byte = static_cast<unsigned char>(s[pos + i]);
        x |= std::uint32_t(byte) << (8 * i);
    }
    return x;
}

std::string read_at(int fd, std::uint64_t offset, std::size_t n) {
    std::string bytes(n, char{});
    std::size_t done = 0;
    while (done < n) {
        const auto count = ::pread(fd, bytes.data() + done, n - done,
                                   static_cast<off_t>(offset + done));
        if (count < 0 && errno == EINTR) continue;
        if (count < 0) io_error("pread");
        if (count == 0) throw std::runtime_error("file changed during scan");
        done += static_cast<std::size_t>(count);
    }
    return bytes;
}
} // namespace

Log::Log(const std::string& path, Mode mode) {
    if (path.find(char{}) != std::string::npos) throw std::invalid_argument("NUL in path");
    int flags = mode == Mode::inspect ? O_RDONLY : (O_RDWR | O_APPEND);
    if (mode == Mode::create) flags |= O_CREAT;
    fd_ = ::open(path.c_str(), flags | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600);
    if (fd_ < 0) io_error("open log");
    try {
        struct stat st {};
        if (::fstat(fd_, &st) < 0) io_error("fstat");
        if (!S_ISREG(st.st_mode)) throw std::invalid_argument("expected a regular file");
        if (::flock(fd_, LOCK_EX | LOCK_NB) < 0) io_error("lock log");
        if (mode == Mode::create) sync_parent(path);
    } catch (...) {
        ::close(fd_);
        throw;
    }
}

Log::~Log() { ::close(fd_); }

void Log::append(const std::string& key, const std::string* value) {
    std::string data = key;
    if (value) data += *value;
    std::string frame(magic);
    encode32(frame, static_cast<std::uint32_t>(key.size()));
    encode32(frame, value ? static_cast<std::uint32_t>(value->size()) : tombstone);
    encode32(frame, crc32(data));
    encode32(frame, crc32(frame));
    frame += data;

    std::size_t done = 0;
    while (done < frame.size()) {
        const auto count = ::write(fd_, frame.data() + done, frame.size() - done);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0) io_error("append");
        if (count == 0) throw std::runtime_error("append made no progress");
        done += static_cast<std::size_t>(count);
    }
    sync_file(fd_);
}

Report Log::scan(const Visitor& visit) const {
    struct stat st {};
    if (::fstat(fd_, &st) < 0) io_error("fstat");
    Report r;
    r.total_bytes = static_cast<std::uint64_t>(st.st_size);
    while (r.valid_bytes < r.total_bytes) {
        const auto left = r.total_bytes - r.valid_bytes;
        const auto head = read_at(fd_, r.valid_bytes, std::min<std::uint64_t>(header_size, left));
        const std::string_view h(head);
        if (h.substr(0, magic.size()) != magic.substr(0, h.size())) {
            r.state = State::corrupt;
            break;
        }
        if (left < header_size) {
            r.state = State::incomplete;
            break;
        }
        const auto k = decode32(h, 4);
        const auto v = decode32(h, 8);
        const bool deleted = v == tombstone;
        // A damaged length field must never be trusted to justify truncation.
        if (crc32(h.substr(0, 16)) != decode32(h, 16) || k == 0 ||
            k > Store::max_key || (!deleted && v > Store::max_value)) {
            r.state = State::corrupt;
            break;
        }
        const std::size_t size = k + (deleted ? 0u : v);
        if (left - header_size < size) {
            r.state = State::incomplete;
            break;
        }
        const auto data = read_at(fd_, r.valid_bytes + header_size, size);
        if (crc32(data) != decode32(h, 12)) {
            r.state = State::corrupt;
            break;
        }
        const std::string_view payload(data);
        if (visit) visit(payload.substr(0, k), payload.substr(k), deleted);
        ++r.records;
        r.valid_bytes += header_size + size;
    }
    return r;
}

Report Log::repair() {
    const auto r = scan();
    if (r.state == State::corrupt) throw RecoveryError(r);
    if (r.state == State::incomplete) {
        if (::ftruncate(fd_, static_cast<off_t>(r.valid_bytes)) < 0) io_error("repair");
        sync_file(fd_);
    }
    return r;
}

} // namespace keelkv
