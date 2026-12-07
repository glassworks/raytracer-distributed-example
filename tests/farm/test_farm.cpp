// A controller and workers on this machine, over real connections.
#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "controller/controller.h"
#include "image/image.h"
#include "net/connection.h"
#include "protocol/messages.h"
#include "worker/worker.h"

namespace {

const int WIDTH = 48;
const int HEIGHT = 32;

// A small image whose pixels differ, saved where the test runs.
Image source() {
    Image image(WIDTH, HEIGHT);
    std::vector<unsigned char> pixels;
    for (int i = 0; i < WIDTH * HEIGHT * 3; i++) {
        pixels.push_back(static_cast<unsigned char>(i * 7 % 256));
    }
    image.paste(0, 0, WIDTH, HEIGHT, pixels);
    return image;
}

ControllerOptions quickRender() {
    source().save("test_farm_source.png");
    ControllerOptions options;
    options.scene = "test_farm_source.png";
    options.port = 0;
    options.tiles = 24;
    options.minWaitMs = 0;
    options.maxWaitMs = 5;
    options.timeoutSeconds = 1;
    return options;
}

WorkerOptions quietWorker(int port, const std::string& login) {
    WorkerOptions options;
    options.host = "127.0.0.1";
    options.port = port;
    options.group = "test";
    options.login = login;
    options.quiet = true;
    return options;
}

bool sameAsSource(const std::string& folder) {
    Image result = Image::load(folder + "/image.png");
    return result.copy(0, 0, WIDTH, HEIGHT) == source().copy(0, 0, WIDTH, HEIGHT);
}

} // namespace

TEST_CASE("Three workers render every tile, and the image comes back whole", "[farm]") {
    auto controller = std::make_unique<Controller>(quickRender());
    std::atomic<bool> stop(false);
    std::vector<std::thread> workers;
    for (int i = 0; i < 3; i++) {
        WorkerOptions options = quietWorker(controller->port(), "worker-" + std::to_string(i));
        workers.emplace_back([options, &stop] { Worker(options).run(stop); });
    }
    std::string folder = controller->run();
    stop = true;
    controller.reset(); // stops listening: the workers stop waiting for it
    for (std::thread& worker : workers) {
        worker.join();
    }
    REQUIRE(sameAsSource(folder));
}

TEST_CASE("The tile of a worker that goes silent goes to another worker", "[farm]") {
    auto controller = std::make_unique<Controller>(quickRender());
    std::string folder;
    std::thread render([&] { folder = controller->run(); });

    // A worker that takes the first tile and never answers, as if its network had gone.
    std::unique_ptr<Connection> silent = Connection::open("127.0.0.1", controller->port());
    REQUIRE(silent);
    REQUIRE(silent->send(helloLine({"test", "silent"})));
    std::string line;
    REQUIRE(silent->readLine(line, Clock::now() + std::chrono::seconds(5)));
    REQUIRE(line.rfind("TASK 0 ", 0) == 0);

    // Then one that works: after a second, it gets the silent worker's tile too.
    std::atomic<bool> stop(false);
    WorkerOptions options = quietWorker(controller->port(), "steady");
    std::thread worker([options, &stop] { Worker(options).run(stop); });
    render.join();
    stop = true;
    controller.reset();
    worker.join();
    REQUIRE(sameAsSource(folder));
}
