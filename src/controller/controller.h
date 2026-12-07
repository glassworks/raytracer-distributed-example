#pragma once

#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <vector>

#include "console/console.h"
#include "farm/task_queue.h"
#include "farm/tiles.h"
#include "image/image.h"
#include "net/connection.h"
#include "protocol/messages.h"

struct ControllerOptions {
    // The image to split.
    std::string scene = "images/example.png";
    // 24600 is used by no common program. 0 lets the system choose a free port.
    int port = 24600;
    // About how many squares.
    int tiles = 300;
    // Each task asks its worker to wait between these two, at random.
    int minWaitMs = 1000;
    int maxWaitMs = 3000;
    // A tile with no result after its wait plus this goes to another worker.
    int timeoutSeconds = 10;
};

// Splits an image into tiles, deals them out to workers one at a time, and
// puts the image back together from their results. See docs/rfc.md.
//
// Each connected worker has a thread of its own, which loops: take a tile
// from the queue, send it, wait for the result. The tiles are shared in a
// TaskQueue, so a tile lost with its worker is simply taken by another.
class Controller {
  public:
    // Loads the image and starts listening. Throws std::runtime_error if it
    // can't do either.
    explicit Controller(const ControllerOptions& options);

    int port() const;
    // Deals out every tile, then saves the image and the report in runs/,
    // closes every connection, and returns the run's folder.
    std::string run();

  private:
    // What's known of a worker, by group and login, across its connections.
    struct WorkerRecord {
        std::string group;
        std::string login;
        int tiles = 0;
        int lost = 0;
    };

    // One worker's connection, in its own thread, until it goes away or the
    // render is over.
    void serve(std::unique_ptr<Connection> connection);
    void work(Connection& connection, const Hello& hello);
    // Sends a tile and waits for its result. Empty if all went well, or what went wrong.
    std::string deal(Connection& connection, int id, std::mt19937& random);
    int connected();
    std::string save(double seconds);

    ControllerOptions _options;
    Image _image;
    std::vector<Tile> _tiles;
    TaskQueue _queue;
    Listener _listener;
    Console _console;

    // Guards everything below: every worker's thread uses them.
    std::mutex _mutex;
    Image _result;
    std::vector<WorkerRecord> _workers;
    std::vector<Connection*> _open;
    int _connected = 0;
    int _reassigned = 0;
};
