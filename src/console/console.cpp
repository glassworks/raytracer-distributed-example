#include "console/console.h"

#include <unistd.h>

#include <iostream>

namespace {

// Back to the start of the line, and erase it.
const char* CLEAR_LINE = "\r\x1b[K";

} // namespace

Console::Console() : _terminal(isatty(STDOUT_FILENO) != 0) {}

void Console::line(const std::string& text) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_terminal && !_bar.empty()) {
        std::cout << CLEAR_LINE << text << "\n" << _bar << std::flush;
    } else {
        std::cout << text << std::endl;
    }
}

void Console::progress(int done, int total, int workers) {
    std::lock_guard<std::mutex> lock(_mutex);
    const int width = 30;
    int filled = total > 0 ? done * width / total : width;
    std::string bar = "[" + std::string(filled, '#') + std::string(width - filled, '.') + "] " +
                      std::to_string(done) + "/" + std::to_string(total) + " tiles, " +
                      std::to_string(workers) + (workers == 1 ? " worker" : " workers");
    if (_terminal) {
        _bar = bar;
        std::cout << CLEAR_LINE << _bar << std::flush;
        return;
    }
    int tenth = total > 0 ? done * 10 / total : 10;
    if (tenth != _lastTenth) {
        _lastTenth = tenth;
        std::cout << bar << std::endl;
    }
}

void Console::finish() {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_terminal && !_bar.empty()) {
        std::cout << std::endl;
    }
    _bar.clear();
}
