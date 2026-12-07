#include "controller/controller.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <thread>

namespace {

// How long a new connection has to say HELLO.
const std::chrono::seconds HELLO_TIME(10);

// The run's folder name: the date and time.
std::string timestamp() {
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    char text[32];
    std::strftime(text, sizeof text, "%Y-%m-%d_%H-%M-%S", &local);
    return text;
}

// A text in JSON, between quotes.
std::string quoted(const std::string& text) {
    std::string result = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\') {
            result += '\\';
        }
        result += c;
    }
    return result + "\"";
}

std::string seconds(double value) {
    std::ostringstream text;
    text << std::fixed << std::setprecision(1) << value;
    return text.str();
}

} // namespace

Controller::Controller(const ControllerOptions& options)
    : _options(options), _image(Image::load(options.scene)),
      _tiles(splitIntoTiles(_image.width(), _image.height(), options.tiles)),
      _queue(static_cast<int>(_tiles.size())), _listener(options.port),
      _result(_image.width(), _image.height()) {}

int Controller::port() const { return _listener.port(); }

std::string Controller::run() {
    const Tile& first = _tiles.front();
    _console.line("Controller: " + _options.scene + ", " + std::to_string(_image.width()) + "×" +
                  std::to_string(_image.height()) + ", in " + std::to_string(_tiles.size()) +
                  " tiles of " + std::to_string(first.width) + "×" + std::to_string(first.height));
    _console.line("Each worker waits " + std::to_string(_options.minWaitMs) + " to " +
                  std::to_string(_options.maxWaitMs) + " ms per tile. A tile with no result " +
                  std::to_string(_options.timeoutSeconds) +
                  " s after that goes to another worker.");
    _console.line("Listening on port " + std::to_string(port()) + ", for workers started with " +
                  "make worker CONTROLLER=<this machine's address>:" + std::to_string(port()) +
                  " GROUP=<group> LOGIN=<login>");

    // The render starts at once: tiles go out as soon as workers arrive.
    Clock::time_point start = Clock::now();
    std::vector<std::thread> threads;
    while (!_queue.finished()) {
        std::unique_ptr<Connection> connection = _listener.accept(200);
        if (connection && !_queue.finished()) {
            threads.emplace_back(
                [this, c = std::move(connection)]() mutable { serve(std::move(c)); });
        }
    }
    double elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    _console.finish();

    // Every tile is in: close every connection. Each worker then waits for
    // the next controller.
    {
        std::lock_guard<std::mutex> lock(_mutex);
        for (Connection* connection : _open) {
            connection->shutdown();
        }
    }
    for (std::thread& thread : threads) {
        thread.join();
    }
    return save(elapsed);
}

void Controller::serve(std::unique_ptr<Connection> connection) {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _open.push_back(connection.get());
    }
    std::string line;
    Hello hello;
    if (connection->readLine(line, Clock::now() + HELLO_TIME) && parseHello(line, hello)) {
        if (!_queue.finished()) {
            work(*connection, hello);
        }
    } else if (!_queue.finished()) {
        _console.line(connection->peer() + " didn't say HELLO: disconnected");
    }
    std::lock_guard<std::mutex> lock(_mutex);
    _open.erase(std::find(_open.begin(), _open.end(), connection.get()));
}

void Controller::work(Connection& connection, const Hello& hello) {
    std::string who = hello.login + " (" + hello.group + ")";
    std::size_t index = 0;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        while (index < _workers.size() &&
               (_workers[index].group != hello.group || _workers[index].login != hello.login)) {
            index++;
        }
        if (index == _workers.size()) {
            _workers.push_back({hello.group, hello.login});
        }
        _connected++;
    }
    _console.line(who + " joined");

    std::mt19937 random(std::random_device{}());
    int id = 0;
    while (_queue.take(id)) {
        std::string problem = deal(connection, id, random);
        if (!problem.empty()) {
            _queue.giveBack(id);
            {
                std::lock_guard<std::mutex> lock(_mutex);
                _workers[index].lost++;
                _reassigned++;
            }
            _console.line(who + " " + problem + ": tile " + std::to_string(id) +
                          " goes to another worker");
            break;
        }
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _workers[index].tiles++;
        }
        _console.progress(_queue.done(), _queue.total(), connected());
    }

    {
        std::lock_guard<std::mutex> lock(_mutex);
        _connected--;
    }
    if (!_queue.finished()) {
        _console.line(who + " left");
    }
}

std::string Controller::deal(Connection& connection, int id, std::mt19937& random) {
    const Tile& tile = _tiles[id];
    std::uniform_int_distribution<int> waits(_options.minWaitMs, _options.maxWaitMs);
    TaskHeader task{tile.id, tile.x, tile.y, tile.width, tile.height, waits(random)};
    std::vector<unsigned char> pixels = _image.copy(tile.x, tile.y, tile.width, tile.height);
    if (!connection.send(taskLine(task)) || !connection.send(pixels)) {
        return "is gone";
    }

    // The worker has its wait, and then the timeout, to answer.
    Deadline deadline = Clock::now() + std::chrono::milliseconds(task.waitMs) +
                        std::chrono::seconds(_options.timeoutSeconds);
    // Why a read failed: the worker went silent, or its connection closed.
    auto silentOrGone = [&]() -> std::string {
        if (Clock::now() >= deadline) {
            return "sent no result in " +
                   std::to_string(task.waitMs / 1000 + _options.timeoutSeconds) + " s";
        }
        return "is gone";
    };

    std::string line;
    if (!connection.readLine(line, deadline)) {
        return silentOrGone();
    }
    ResultHeader result{};
    if (!parseResult(line, result) || result.id != id || result.bytes != pixels.size()) {
        return "sent a wrong result";
    }
    std::vector<unsigned char> returned;
    if (!connection.readBytes(returned, result.bytes, deadline)) {
        return silentOrGone();
    }
    // Every result is checked: here, the worker must send the pixels back unchanged.
    if (returned != pixels) {
        return "sent a wrong result";
    }

    if (_queue.complete(id)) {
        std::lock_guard<std::mutex> lock(_mutex);
        _result.paste(tile.x, tile.y, tile.width, tile.height, returned);
    }
    return "";
}

int Controller::connected() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _connected;
}

std::string Controller::save(double elapsed) {
    std::sort(_workers.begin(), _workers.end(), [](const WorkerRecord& a, const WorkerRecord& b) {
        return a.group != b.group ? a.group < b.group : a.login < b.login;
    });
    std::string folder = "runs/" + timestamp();
    std::filesystem::create_directories(folder);
    _result.save(folder + "/image.png");

    std::ofstream report(folder + "/report.json");
    report << "{\n"
           << "  \"source\": " << quoted(_options.scene) << ",\n"
           << "  \"image\": \"image.png\",\n"
           << "  \"width\": " << _image.width() << ",\n"
           << "  \"height\": " << _image.height() << ",\n"
           << "  \"tiles\": " << _tiles.size() << ",\n"
           << "  \"seconds\": " << seconds(elapsed) << ",\n"
           << "  \"reassigned\": " << _reassigned << ",\n"
           << "  \"workers\": [\n";
    for (std::size_t i = 0; i < _workers.size(); i++) {
        const WorkerRecord& worker = _workers[i];
        report << "    {\"group\": " << quoted(worker.group) << ", \"login\": "
               << quoted(worker.login) << ", \"tiles\": " << worker.tiles
               << ", \"lost\": " << worker.lost << "}" << (i + 1 < _workers.size() ? "," : "")
               << "\n";
    }
    report << "  ]\n}\n";

    _console.line("Done in " + seconds(elapsed) + " s. " + std::to_string(_reassigned) +
                  " tiles went to another worker. Saved " + folder + "/image.png");
    for (const WorkerRecord& worker : _workers) {
        _console.line("  " + worker.login + " (" + worker.group + "): " +
                      std::to_string(worker.tiles) + " tiles" +
                      (worker.lost > 0 ? ", lost " + std::to_string(worker.lost) : ""));
    }
    return folder;
}
