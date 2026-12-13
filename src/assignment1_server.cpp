#include "protocol.hpp"
#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <netinet/in.h>
#include <csignal>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

static bool read_full(int fd, void* dst, size_t n) {
    auto* p = static_cast<unsigned char*>(dst); size_t done = 0;
    while (done < n) { ssize_t r = ::read(fd, p + done, n - done);
        if (r > 0) done += static_cast<size_t>(r); else if (r == 0) return false;
        else if (errno != EINTR) return false;
    } return true;
}
static bool write_all(int fd, const void* src, size_t n) {
    auto* p = static_cast<const unsigned char*>(src); size_t done = 0;
    while (done < n) { ssize_t r = ::write(fd, p + done, n - done);
        if (r > 0) done += static_cast<size_t>(r); else if (r < 0 && errno == EINTR) continue; else return false;
    } return true;
}
static bool serve_one(int fd) {
    for (;;) {
        unsigned char h[4]; if (!read_full(fd, h, 4)) return false;
        uint32_t n = decode_le32(h); if (n > MAX_FRAME) return false;
        std::vector<unsigned char> payload(n);
        if (n && !read_full(fd, payload.data(), n)) return false;
        std::printf("received %u bytes: ", n);
        if (n) std::fwrite(payload.data(), 1, n, stdout);
        std::printf("\n"); std::fflush(stdout);
        if (!write_all(fd, h, 4) || (n && !write_all(fd, payload.data(), n))) return false;
    }
}
int main() {
    std::signal(SIGPIPE, SIG_IGN);
    int s = ::socket(AF_INET, SOCK_STREAM, 0); if (s < 0) { std::perror("socket"); return 1; }
    int yes = 1; if (setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) < 0) { std::perror("setsockopt"); close(s); return 1; }
    sockaddr_in addr{}; addr.sin_family = AF_INET; addr.sin_port = htons(1234); addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof addr) < 0 || listen(s, 128) < 0) { std::perror("bind/listen"); close(s); return 1; }
    std::puts("Assignment 1 server listening on 0.0.0.0:1234");
    for (;;) { int c = accept(s, nullptr, nullptr); if (c < 0) { if (errno == EINTR) continue; std::perror("accept"); continue; }
        serve_one(c); close(c);
    }
}
