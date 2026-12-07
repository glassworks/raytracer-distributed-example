// The example farm: a controller, a worker, or a demo with both. See README.md.
#include <algorithm>
#include <atomic>
#include <cctype>
#include <csignal>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "controller/controller.h"
#include "protocol/messages.h"
#include "worker/worker.h"

namespace {

const std::string DEFAULT_IMAGE = "images/example.png";

const char* USAGE = R"(Usage:
  farm controller [--scene images/example.png] [--port 24600] [--tiles 300]
                  [--min-wait 1000] [--max-wait 3000] [--timeout 10]
  farm worker --controller <host:port> --group <name> --login <login>
  farm demo [--workers 4] [--scene images/example.png] [--tiles 300]
            [--min-wait 50] [--max-wait 250] [--timeout 10]
)";

// A mistake in the command: the usage is shown with it.
class UsageError : public std::runtime_error {
  public:
    explicit UsageError(const std::string& what) : std::runtime_error(what) {}
};

// The options after the mode: --name value.
class Options {
  public:
    Options(int argc, char* argv[]) {
        for (int i = 2; i < argc; i += 2) {
            std::string name = argv[i];
            if (name.rfind("--", 0) != 0 || i + 1 >= argc) {
                throw UsageError("expected --name value, got " + name);
            }
            _values[name.substr(2)] = argv[i + 1];
        }
    }

    std::string text(const std::string& name, const std::string& fallback) {
        auto found = _values.find(name);
        if (found == _values.end()) {
            return fallback;
        }
        std::string value = found->second;
        _values.erase(found);
        return value;
    }

    int number(const std::string& name, int fallback) {
        std::string value = text(name, std::to_string(fallback));
        try {
            std::size_t used = 0;
            int number = std::stoi(value, &used);
            if (used == value.size() && number >= 0) {
                return number;
            }
        } catch (const std::exception&) {
        }
        throw UsageError("--" + name + " needs a whole number, not \"" + value + "\"");
    }

    // A misspelt option is an error, rather than silently ignored.
    void checkAllUsed() const {
        if (!_values.empty()) {
            throw UsageError("unknown option --" + _values.begin()->first);
        }
    }

  private:
    std::map<std::string, std::string> _values;
};

// The farm gives every controller the course's scene file. This example has
// no raytracer: given anything but a PNG, it splits its own image instead.
std::string imageFor(const std::string& scene) {
    std::string end = scene.size() >= 4 ? scene.substr(scene.size() - 4) : "";
    std::transform(end.begin(), end.end(), end.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (end == ".png") {
        return scene;
    }
    std::cout << scene << " isn't a PNG. This example has no raytracer: it splits "
              << DEFAULT_IMAGE << " instead." << std::endl;
    return DEFAULT_IMAGE;
}

ControllerOptions controllerOptions(Options& options, int minWait, int maxWait) {
    ControllerOptions settings;
    settings.scene = imageFor(options.text("scene", DEFAULT_IMAGE));
    settings.tiles = options.number("tiles", 300);
    settings.minWaitMs = options.number("min-wait", minWait);
    settings.maxWaitMs = options.number("max-wait", maxWait);
    settings.timeoutSeconds = options.number("timeout", 10);
    if (settings.tiles < 1) {
        throw UsageError("--tiles must be 1 or more");
    }
    if (settings.minWaitMs > settings.maxWaitMs) {
        throw UsageError("--min-wait must not be more than --max-wait");
    }
    if (settings.timeoutSeconds < 1) {
        throw UsageError("--timeout must be 1 second or more");
    }
    return settings;
}

int runController(Options& options) {
    int port = options.number("port", 24600);
    ControllerOptions settings = controllerOptions(options, 1000, 3000);
    settings.port = port;
    options.checkAllUsed();
    Controller(settings).run();
    return 0;
}

int runWorker(Options& options) {
    std::string address = options.text("controller", "");
    WorkerOptions settings;
    settings.group = options.text("group", "");
    settings.login = options.text("login", "");
    options.checkAllUsed();

    std::size_t colon = address.rfind(':');
    if (colon == std::string::npos || colon == 0) {
        throw UsageError("give the controller's address: CONTROLLER=<host:port>, such as "
                         "CONTROLLER=192.168.1.20:24600");
    }
    settings.host = address.substr(0, colon);
    try {
        settings.port = std::stoi(address.substr(colon + 1));
    } catch (const std::exception&) {
        throw UsageError("the controller's port isn't a number: " + address);
    }
    if (!isName(settings.group)) {
        throw UsageError("give your group's name: GROUP=<name>, such as GROUP=rayban");
    }
    if (!isName(settings.login)) {
        throw UsageError("give your GitHub login: LOGIN=<login>");
    }

    std::atomic<bool> stop(false);
    Worker(settings).run(stop); // until Ctrl-C
    return 0;
}

// A controller and its workers, in one program, on this machine.
int runDemo(Options& options) {
    int count = options.number("workers", 4);
    ControllerOptions settings = controllerOptions(options, 50, 250);
    settings.port = 0; // any free port
    options.checkAllUsed();

    std::atomic<bool> stop(false);
    std::vector<std::thread> workers;
    {
        Controller controller(settings);
        for (int i = 1; i <= count; i++) {
            WorkerOptions worker;
            worker.host = "127.0.0.1";
            worker.port = controller.port();
            worker.group = "demo";
            worker.login = "worker-" + std::to_string(i);
            worker.quiet = true;
            workers.emplace_back([worker, &stop]() { Worker(worker).run(stop); });
        }
        controller.run();
        stop = true;
    } // the controller stops listening: its workers stop waiting for it
    for (std::thread& worker : workers) {
        worker.join();
    }
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    // Writing to a worker that has gone away must fail, not end the program.
    std::signal(SIGPIPE, SIG_IGN);

    std::string mode = argc >= 2 ? argv[1] : "";
    try {
        Options options(argc, argv);
        if (mode == "controller") {
            return runController(options);
        }
        if (mode == "worker") {
            return runWorker(options);
        }
        if (mode == "demo") {
            return runDemo(options);
        }
        std::cerr << USAGE;
        return 2;
    } catch (const UsageError& error) {
        std::cerr << "Error: " << error.what() << "\n\n" << USAGE;
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << std::endl;
        return 1;
    }
}
