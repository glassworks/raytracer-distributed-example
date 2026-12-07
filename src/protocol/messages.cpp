#include "protocol/messages.h"

#include <charconv>
#include <climits>
#include <sstream>
#include <vector>

namespace {

// No tile is bigger than this: a bad number can't make us allocate gigabytes.
const std::size_t MAX_TILE_BYTES = 16 * 1024 * 1024;

// The words of a line.
std::vector<std::string> words(const std::string& line) {
    std::vector<std::string> result;
    std::istringstream in(line);
    std::string word;
    while (in >> word) {
        result.push_back(word);
    }
    return result;
}

// A whole number, 0 or more, from a word. False if the word isn't one.
bool toNumber(const std::string& word, long long& value) {
    const char* end = word.data() + word.size();
    std::from_chars_result read = std::from_chars(word.data(), end, value);
    return read.ec == std::errc() && read.ptr == end && value >= 0;
}

bool toInt(const std::string& word, int& value) {
    long long number = 0;
    if (!toNumber(word, number) || number > INT_MAX) {
        return false;
    }
    value = static_cast<int>(number);
    return true;
}

bool toBytes(const std::string& word, std::size_t& value) {
    long long number = 0;
    if (!toNumber(word, number) || static_cast<unsigned long long>(number) > MAX_TILE_BYTES) {
        return false;
    }
    value = static_cast<std::size_t>(number);
    return true;
}

} // namespace

std::size_t pixelBytes(int width, int height) {
    return static_cast<std::size_t>(width) * height * 3;
}

bool isName(const std::string& word) {
    if (word.empty() || word.size() > 39) {
        return false;
    }
    for (char c : word) {
        bool allowed = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                       c == '-' || c == '_' || c == '.';
        if (!allowed) {
            return false;
        }
    }
    return true;
}

std::string helloLine(const Hello& hello) {
    return "HELLO " + hello.group + " " + hello.login + "\n";
}

std::string taskLine(const TaskHeader& task) {
    return "TASK " + std::to_string(task.id) + " " + std::to_string(task.x) + " " +
           std::to_string(task.y) + " " + std::to_string(task.width) + " " +
           std::to_string(task.height) + " " + std::to_string(task.waitMs) + " " +
           std::to_string(pixelBytes(task.width, task.height)) + "\n";
}

std::string resultLine(const ResultHeader& result) {
    return "RESULT " + std::to_string(result.id) + " " + std::to_string(result.bytes) + "\n";
}

bool parseHello(const std::string& line, Hello& hello) {
    std::vector<std::string> w = words(line);
    if (w.size() != 3 || w[0] != "HELLO" || !isName(w[1]) || !isName(w[2])) {
        return false;
    }
    hello.group = w[1];
    hello.login = w[2];
    return true;
}

bool parseTask(const std::string& line, TaskHeader& task) {
    std::vector<std::string> w = words(line);
    std::size_t bytes = 0;
    if (w.size() != 8 || w[0] != "TASK" || !toInt(w[1], task.id) || !toInt(w[2], task.x) ||
        !toInt(w[3], task.y) || !toInt(w[4], task.width) || !toInt(w[5], task.height) ||
        !toInt(w[6], task.waitMs) || !toBytes(w[7], bytes)) {
        return false;
    }
    // The size is given so that a reader knows how much follows; it must be the tile's.
    return task.width > 0 && task.height > 0 && bytes == pixelBytes(task.width, task.height);
}

bool parseResult(const std::string& line, ResultHeader& result) {
    std::vector<std::string> w = words(line);
    return w.size() == 3 && w[0] == "RESULT" && toInt(w[1], result.id) &&
           toBytes(w[2], result.bytes);
}
