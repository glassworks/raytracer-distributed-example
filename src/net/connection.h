#pragma once

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

using Clock = std::chrono::steady_clock;

// When a read gives up.
using Deadline = Clock::time_point;
// A read that waits for ever.
const Deadline NEVER = Deadline::max();

// A TCP connection, with POSIX sockets. Reads give up at a deadline, so that
// a peer that goes silent can't block a thread for ever.
class Connection {
  public:
    Connection(int fd, std::string peer);
    ~Connection();
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

    // Connects to host:port. Null if nobody answers there.
    static std::unique_ptr<Connection> open(const std::string& host, int port);

    // False if the connection is closed.
    bool send(const std::string& text);
    bool send(const std::vector<unsigned char>& bytes);

    // A line, without its '\n'. False if the connection closed, the deadline
    // passed, or the line is too long to be one of ours.
    bool readLine(std::string& line, Deadline deadline);
    // Exactly `count` bytes. False if the connection closed or the deadline passed.
    bool readBytes(std::vector<unsigned char>& bytes, std::size_t count, Deadline deadline);

    // Wakes up a thread waiting to read it: from now on, its reads fail.
    void shutdown();

    // Who is at the other end, as address:port.
    const std::string& peer() const;

  private:
    // Waits for more bytes, and adds them to _buffer. False if the connection
    // closed or the deadline passed.
    bool receive(Deadline deadline);
    bool sendBytes(const char* data, std::size_t size);

    int _fd;
    std::string _peer;
    // Bytes received but not read yet.
    std::string _buffer;
};

// Waits for connections on a port, on every network interface.
class Listener {
  public:
    // Port 0 lets the system choose one. Throws std::runtime_error if the
    // port is taken.
    explicit Listener(int port);
    ~Listener();
    Listener(const Listener&) = delete;
    Listener& operator=(const Listener&) = delete;

    int port() const;
    // Waits up to `milliseconds` for a connection. Null if none came.
    std::unique_ptr<Connection> accept(int milliseconds);

  private:
    int _fd;
    int _port;
};
