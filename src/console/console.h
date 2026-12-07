#pragma once

#include <mutex>
#include <string>

// What the controller prints: lines of news, above a progress bar that stays
// on the last line. Every thread may use it.
class Console {
  public:
    Console();

    // A line of news, such as "alice (rayban) joined".
    void line(const std::string& text);
    // Redraws the progress bar. Without a terminal, as in a log file, prints
    // it as a line every tenth of the way instead.
    void progress(int done, int total, int workers);
    // Leaves the progress bar as it is, and goes on to the next line.
    void finish();

  private:
    std::mutex _mutex;
    bool _terminal;
    std::string _bar;
    int _lastTenth = -1;
};
