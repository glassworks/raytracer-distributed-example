#pragma once

#include <atomic>
#include <string>

#include "net/connection.h"

struct WorkerOptions {
    // The controller's address.
    std::string host;
    int port = 24600;
    // Who the worker belongs to: its group's name and its student's GitHub login.
    std::string group;
    std::string login;
    // Prints nothing, for the workers of `farm demo`.
    bool quiet = false;
};

// Works for one controller after another. For each task, it waits as long as
// the task says, and sends the tile's pixels back unchanged: in a real farm,
// that's where it would render the tile. See docs/rfc.md.
class Worker {
  public:
    explicit Worker(const WorkerOptions& options);

    // Connects to the controller, trying every second until it answers, and
    // works for it. When the controller goes away, waits for the next one in
    // the same way. Until `stop` is set.
    void run(const std::atomic<bool>& stop);

  private:
    // Works for one controller, until its connection closes.
    void serve(Connection& connection);
    void say(const std::string& text) const;

    WorkerOptions _options;
};
