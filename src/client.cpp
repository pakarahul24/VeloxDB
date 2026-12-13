#include "protocol.hpp"
#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <netinet/in.h>
#include <csignal>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

static bool write_all(int fd, const void* src, size_t n) {
    const auto* p = static_cast<const unsigned char*>(src); size_t done = 0;
    while (done < n) { ssize_t w = write(fd, p + done, n - done); if (w > 0) done += w; else if (w < 0 && errno == EINTR) continue; else return false; }
    return true;
}
static bool read_full(int fd, void* dst, size_t n) {
    auto* p = static_cast<unsigned char*>(dst); size_t done = 0;
    while (done < n) { ssize_t r = read(fd, p + done, n - done); if (r > 0) done += r; else if (r < 0 && errno == EINTR) continue; else return false; }
    return true;
}
int main() {
    std::signal(SIGPIPE, SIG_IGN);
    int fd = socket(AF_INET, SOCK_STREAM, 0); if (fd < 0) { perror("socket"); return 1; }
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(1234); inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) < 0) { perror("connect"); close(fd); return 1; }
    const char* msgs[] = {"hello", "second request", "POSIX TCP echo"};
    for (const char* m : msgs) {
        std::string s(m); auto packet = frame(s);
        if (!write_all(fd, packet.data(), packet.size())) { perror("write"); close(fd); return 1; }
        unsigned char h[4]; if (!read_full(fd, h, 4)) { std::fprintf(stderr, "server closed before reply\n"); close(fd); return 1; }
        uint32_t n = decode_le32(h); if (n > MAX_FRAME) { std::fprintf(stderr, "invalid response length\n"); close(fd); return 1; }
        std::vector<char> body(n); if (n && !read_full(fd, body.data(), n)) { std::fprintf(stderr, "incomplete reply\n"); close(fd); return 1; }
        std::printf("reply (%u bytes): ", n); if (n) std::fwrite(body.data(), 1, n, stdout); std::puts("");
    }
    close(fd);
}
