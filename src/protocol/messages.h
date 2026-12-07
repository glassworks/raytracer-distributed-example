#pragma once

#include <cstddef>
#include <string>

// The three messages of docs/rfc.md. Each is a line of text ending with '\n'.
// TASK and RESULT end with a number of bytes, and the tile's pixels follow.

// Worker to controller, first: who it is.
struct Hello {
    std::string group;
    std::string login;
};

// Controller to worker: a tile to render, and how long to take over it.
struct TaskHeader {
    int id;
    int x;
    int y;
    int width;
    int height;
    int waitMs;
};

// Worker to controller: a tile's pixels.
struct ResultHeader {
    int id;
    std::size_t bytes;
};

// The size of a tile's pixels: 3 bytes per pixel.
std::size_t pixelBytes(int width, int height);

// A group's name or a login: 1 to 39 letters, digits, '-', '_' or '.'.
bool isName(const std::string& word);

std::string helloLine(const Hello& hello);
std::string taskLine(const TaskHeader& task);
std::string resultLine(const ResultHeader& result);

// Each reads a line, without its '\n'. False if it isn't that message, or
// isn't well formed.
bool parseHello(const std::string& line, Hello& hello);
bool parseTask(const std::string& line, TaskHeader& task);
bool parseResult(const std::string& line, ResultHeader& result);
