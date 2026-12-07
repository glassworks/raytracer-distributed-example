#pragma once

#include <condition_variable>
#include <deque>
#include <mutex>
#include <vector>

// The tiles still to render, shared by the threads of every connected worker.
// A tile is taken by one worker at a time. If that worker goes away, the tile
// is given back, and the next worker to ask takes it.
class TaskQueue {
  public:
    // Tiles 0 to count - 1, all waiting.
    explicit TaskQueue(int count);

    // Waits until a tile is waiting, and takes it. Returns false, without
    // waiting any longer, once every tile is done.
    bool take(int& id);
    // A tile's result came in. Returns false if the tile was already done.
    bool complete(int id);
    // A tile's worker went away without its result: the tile waits again,
    // first in line, so that it isn't the last to finish.
    void giveBack(int id);

    int done() const;
    int total() const;
    bool finished() const;

  private:
    mutable std::mutex _mutex;
    std::condition_variable _changed;
    std::deque<int> _waiting;
    std::vector<bool> _done;
    int _doneCount = 0;
};
