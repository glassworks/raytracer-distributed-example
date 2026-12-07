#include "net/connection.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace {

// Our lines are short: anything longer isn't one of ours.
const std::size_t MAX_LINE = 1024;

// Milliseconds until the deadline, for poll(): -1 waits for ever. At most a
// minute at a time.
int millisecondsLeft(Deadline deadline) {
    if (deadline == NEVER) {
        return -1;
    }
    auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
    if (left.count() < 0) {
        return 0;
    }
    return static_cast<int>(std::min<long long>(left.count(), 60'000));
}

// Small messages go at once, rather than waiting to be grouped (Nagle's
// algorithm). A send that's stuck for 30 seconds fails.
void configure(int fd) {
    int yes = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof yes);
    timeval timeout{};
    timeout.tv_sec = 30;
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
}

} // namespace

// ----------------------------------------------------------------- Connection

Connection::Connection(int fd, std::string peer) : _fd(fd), _peer(std::move(peer)) {
    configure(_fd);
}

Connection::~Connection() { close(_fd); }

std::unique_ptr<Connection> Connection::open(const std::string& host, int port) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC; // IPv4 or IPv6, whichever the name gives
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found) != 0) {
        return nullptr;
    }
    std::unique_ptr<Connection> connection;
    for (addrinfo* address = found; address != nullptr && !connection; address = address->ai_next) {
        int fd = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (fd < 0) {
            continue;
        }
        if (connect(fd, address->ai_addr, address->ai_addrlen) == 0) {
            connection = std::make_unique<Connection>(fd, host + ":" + std::to_string(port));
        } else {
            close(fd);
        }
    }
    freeaddrinfo(found);
    return connection;
}

bool Connection::send(const std::string& text) { return sendBytes(text.data(), text.size()); }

bool Connection::send(const std::vector<unsigned char>& bytes) {
    return sendBytes(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

bool Connection::sendBytes(const char* data, std::size_t size) {
    while (size > 0) {
        ssize_t sent = ::send(_fd, data, size, 0);
        if (sent < 0 && errno == EINTR) {
            continue;
        }
        if (sent <= 0) {
            return false;
        }
        data += sent;
        size -= static_cast<std::size_t>(sent);
    }
    return true;
}

bool Connection::readLine(std::string& line, Deadline deadline) {
    while (true) {
        std::size_t end = _buffer.find('\n');
        if (end != std::string::npos) {
            line = _buffer.substr(0, end);
            _buffer.erase(0, end + 1);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            return true;
        }
        if (_buffer.size() > MAX_LINE || !receive(deadline)) {
            return false;
        }
    }
}

bool Connection::readBytes(std::vector<unsigned char>& bytes, std::size_t count,
                           Deadline deadline) {
    while (_buffer.size() < count) {
        if (!receive(deadline)) {
            return false;
        }
    }
    bytes.assign(_buffer.begin(), _buffer.begin() + static_cast<std::ptrdiff_t>(count));
    _buffer.erase(0, count);
    return true;
}

bool Connection::receive(Deadline deadline) {
    pollfd wanted{_fd, POLLIN, 0};
    while (true) {
        int ready = poll(&wanted, 1, millisecondsLeft(deadline));
        if (ready > 0) {
            break;
        }
        if (ready < 0 && errno != EINTR) {
            return false;
        }
        if (ready == 0 && Clock::now() >= deadline) {
            return false; // the deadline passed
        }
    }
    char chunk[65536];
    ssize_t received = recv(_fd, chunk, sizeof chunk, 0);
    if (received <= 0) {
        return false; // closed by the other end, or shut down
    }
    _buffer.append(chunk, static_cast<std::size_t>(received));
    return true;
}

void Connection::shutdown() { ::shutdown(_fd, SHUT_RDWR); }

const std::string& Connection::peer() const { return _peer; }

// ------------------------------------------------------------------- Listener

Listener::Listener(int port) : _fd(socket(AF_INET, SOCK_STREAM, 0)), _port(port) {
    if (_fd < 0) {
        throw std::runtime_error(std::string("can't open a socket: ") + std::strerror(errno));
    }
    // Lets a controller restart at once on the same port.
    int yes = 1;
    setsockopt(_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY); // every interface: 0.0.0.0
    address.sin_port = htons(static_cast<uint16_t>(port));
    if (bind(_fd, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0 ||
        listen(_fd, 64) != 0) {
        std::string reason = std::strerror(errno);
        close(_fd);
        throw std::runtime_error("can't listen on port " + std::to_string(port) + ": " + reason);
    }
    socklen_t length = sizeof address;
    getsockname(_fd, reinterpret_cast<sockaddr*>(&address), &length);
    _port = ntohs(address.sin_port);
}

Listener::~Listener() { close(_fd); }

int Listener::port() const { return _port; }

std::unique_ptr<Connection> Listener::accept(int milliseconds) {
    pollfd wanted{_fd, POLLIN, 0};
    if (poll(&wanted, 1, milliseconds) <= 0) {
        return nullptr;
    }
    sockaddr_in address{};
    socklen_t length = sizeof address;
    int fd = ::accept(_fd, reinterpret_cast<sockaddr*>(&address), &length);
    if (fd < 0) {
        return nullptr;
    }
    char host[INET_ADDRSTRLEN] = "?";
    inet_ntop(AF_INET, &address.sin_addr, host, sizeof host);
    return std::make_unique<Connection>(fd, std::string(host) + ":" +
                                                std::to_string(ntohs(address.sin_port)));
}
