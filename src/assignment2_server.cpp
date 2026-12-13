#include "buffers.hpp"
#include "protocol.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <fcntl.h>
#include <memory>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

constexpr size_t RING_CAPACITY = MAX_FRAME + 4;
constexpr size_t MAX_CLIENTS = 64;

struct Client {
    int fd;
    RingBuffer incoming{RING_CAPACITY};
    RingBuffer outgoing{RING_CAPACITY};

    explicit Client(int socket_fd) : fd(socket_fd) {}

    bool buffers_ready() const {
        return incoming.capacity() == RING_CAPACITY &&
               outgoing.capacity() == RING_CAPACITY;
    }
};

bool set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return false;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK) >= 0;
}

// Move complete incoming frames into the outgoing buffer.
// Leave incomplete frames in the incoming buffer until more bytes arrive.
bool prepare_replies(Client& client) {
    while (client.incoming.size() >= 4) {
        unsigned char header[4];
        if (!client.incoming.peek(0, header, sizeof(header))) return false;

        const uint32_t length = decode_le32(header);
        if (length > MAX_FRAME) return false;

        const size_t frame_size = 4 + static_cast<size_t>(length);
        if (client.incoming.size() < frame_size) {
            break; // The payload has not fully arrived yet.
        }

        if (client.outgoing.free_space() < frame_size) {
            break; // Wait until some outgoing bytes have been written.
        }

        std::vector<unsigned char> frame(frame_size);
        if (!client.incoming.peek(0, frame.data(), frame_size)) return false;
        if (!client.outgoing.append(frame.data(), frame_size)) return false;
        if (!client.incoming.consume(frame_size)) return false;
    }

    return true;
}

bool read_from_client(Client& client) {
    unsigned char buffer[8192];

    for (;;) {
        if (!prepare_replies(client)) return false;

        if (client.incoming.free_space() == 0) {
            return true; // Stop reading until buffer space becomes available.
        }

        const size_t amount = std::min(
            sizeof(buffer), client.incoming.free_space());

        const ssize_t received = read(client.fd, buffer, amount);

        if (received > 0) {
            if (!client.incoming.append(
                    buffer, static_cast<size_t>(received))) {
                return false;
            }
            continue;
        }

        if (received == 0) return false; // Client disconnected.
        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) return true;

        return false;
    }
}

bool write_to_client(Client& client) {
    unsigned char buffer[8192];

    while (client.outgoing.size() > 0) {
        const size_t amount =
            std::min(sizeof(buffer), client.outgoing.size());

        if (!client.outgoing.peek(0, buffer, amount)) return false;

        const ssize_t sent = write(client.fd, buffer, amount);

        if (sent > 0) {
            if (!client.outgoing.consume(static_cast<size_t>(sent))) {
                return false;
            }

            if (!prepare_replies(client)) return false;
            continue;
        }

        if (sent < 0 && errno == EINTR) continue;
        if (sent < 0 &&
            (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return true;
        }

        return false;
    }

    return true;
}

int main() {
    std::signal(SIGPIPE, SIG_IGN);

    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) {
        perror("socket");
        return 1;
    }

    int reuse = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
                   &reuse, sizeof(reuse)) < 0) {
        perror("setsockopt");
        close(listener);
        return 1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(1234);
    address.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(listener, reinterpret_cast<sockaddr*>(&address),
             sizeof(address)) < 0) {
        perror("bind");
        close(listener);
        return 1;
    }

    if (listen(listener, 128) < 0) {
        perror("listen");
        close(listener);
        return 1;
    }

    if (!set_nonblocking(listener)) {
        perror("fcntl");
        close(listener);
        return 1;
    }

    std::puts("Assignment 2 server listening on 0.0.0.0:1234");

    std::vector<std::unique_ptr<Client>> clients;

    for (;;) {
        // Build one poll entry for the listener and one for every client.
        std::vector<pollfd> descriptors;
        descriptors.reserve(clients.size() + 1);
        descriptors.push_back({listener, POLLIN, 0});

        for (const auto& client : clients) {
            short events = 0;

            if (client->incoming.free_space() > 0) {
                events |= POLLIN;
            }
            if (client->outgoing.size() > 0) {
                events |= POLLOUT;
            }

            descriptors.push_back({client->fd, events, 0});
        }

        const int ready = poll(
            descriptors.data(),
            static_cast<nfds_t>(descriptors.size()),
            -1);

        if (ready < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            break;
        }

        // Handle only the clients that were in this poll snapshot.
        for (size_t i = 1; i < descriptors.size(); ++i) {
            auto it = std::find_if(
                clients.begin(), clients.end(),
                [&](const auto& client) {
                    return client->fd == descriptors[i].fd;
                });

            if (it == clients.end()) continue;

            const short events = descriptors[i].revents;
            bool keep = !(events & (POLLERR | POLLHUP | POLLNVAL));

            if (keep && (events & POLLIN)) {
                keep = read_from_client(**it);
            }

            if (keep && (events & POLLOUT)) {
                keep = write_to_client(**it);
            }

            if (!keep) {
                close((*it)->fd);
                clients.erase(it); // Also frees that client's buffers.
            }
        }

        // Accept all clients waiting in the listener's queue.
        if (descriptors[0].revents & POLLIN) {
            for (;;) {
                int client_fd = accept(listener, nullptr, nullptr);

                if (client_fd < 0) {
                    if (errno == EINTR) continue;
                    if (errno != EAGAIN && errno != EWOULDBLOCK) {
                        perror("accept");
                    }
                    break;
                }

                if (clients.size() >= MAX_CLIENTS ||
                    !set_nonblocking(client_fd)) {
                    close(client_fd);
                    continue;
                }

                std::unique_ptr<Client> client(
                    new (std::nothrow) Client(client_fd));

                if (!client || !client->buffers_ready()) {
                    close(client_fd);
                    continue;
                }

                clients.push_back(std::move(client));
            }
        }
    }

    for (const auto& client : clients) {
        close(client->fd);
    }
    close(listener);
    return 1;
}
