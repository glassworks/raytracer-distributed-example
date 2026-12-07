#include "worker/worker.h"

#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

#include "protocol/messages.h"

Worker::Worker(const WorkerOptions& options) : _options(options) {}

void Worker::run(const std::atomic<bool>& stop) {
    std::string address = _options.host + ":" + std::to_string(_options.port);
    say(_options.login + " (" + _options.group + "): waiting for the controller at " + address);
    while (!stop) {
        std::unique_ptr<Connection> connection = Connection::open(_options.host, _options.port);
        if (connection) {
            say("Connected to the controller at " + address);
            serve(*connection);
            if (!stop) {
                say("Lost the controller: waiting for the next one");
            }
        }
        // Always a pause before trying again: a worker that retries at once
        // can open thousands of connections a second.
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void Worker::serve(Connection& connection) {
    if (!connection.send(helloLine({_options.group, _options.login}))) {
        return;
    }
    std::string line;
    TaskHeader task{};
    std::vector<unsigned char> pixels;
    // A worker has nothing to do between tasks: it waits as long as it takes.
    while (connection.readLine(line, NEVER)) {
        if (!parseTask(line, task)) {
            say("Not a task: \"" + line + "\". Disconnecting");
            return;
        }
        if (!connection.readBytes(pixels, pixelBytes(task.width, task.height), NEVER)) {
            return;
        }

        // The work: a real worker would render the tile here. This one waits.
        std::this_thread::sleep_for(std::chrono::milliseconds(task.waitMs));

        if (!connection.send(resultLine({task.id, pixels.size()})) || !connection.send(pixels)) {
            return;
        }
        say("Tile " + std::to_string(task.id) + ", " + std::to_string(task.width) + "×" +
            std::to_string(task.height) + " at " + std::to_string(task.x) + "," +
            std::to_string(task.y) + ": " + std::to_string(task.waitMs) + " ms");
    }
}

void Worker::say(const std::string& text) const {
    if (!_options.quiet) {
        std::cout << text << std::endl;
    }
}
