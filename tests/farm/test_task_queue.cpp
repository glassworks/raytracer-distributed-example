#include <catch2/catch_test_macros.hpp>

#include <thread>

#include "farm/task_queue.h"

TEST_CASE("Tiles are taken in order, and a tile given back comes first", "[queue]") {
    TaskQueue queue(3);
    int id = -1;
    REQUIRE(queue.take(id));
    REQUIRE(id == 0);
    REQUIRE(queue.take(id));
    REQUIRE(id == 1);
    queue.giveBack(0);
    REQUIRE(queue.take(id));
    REQUIRE(id == 0);
    REQUIRE(queue.take(id));
    REQUIRE(id == 2);
}

TEST_CASE("A tile done twice counts once", "[queue]") {
    TaskQueue queue(2);
    REQUIRE(queue.complete(1));
    REQUIRE_FALSE(queue.complete(1));
    REQUIRE(queue.done() == 1);
    REQUIRE_FALSE(queue.finished());
}

TEST_CASE("A tile done can't be given back", "[queue]") {
    TaskQueue queue(1);
    int id = -1;
    REQUIRE(queue.take(id));
    queue.complete(id);
    queue.giveBack(id);
    REQUIRE(queue.finished());
    REQUIRE_FALSE(queue.take(id));
}

TEST_CASE("A worker waiting for a tile gets the one given back", "[queue]") {
    TaskQueue queue(1);
    int first = -1;
    REQUIRE(queue.take(first));

    int second = -1;
    bool got = false;
    std::thread waiting([&] { got = queue.take(second); });
    queue.giveBack(first);
    waiting.join();
    REQUIRE(got);
    REQUIRE(second == 0);
}

TEST_CASE("A worker waiting for a tile stops waiting when the last is done", "[queue]") {
    TaskQueue queue(1);
    int first = -1;
    REQUIRE(queue.take(first));

    int second = -1;
    bool got = true;
    std::thread waiting([&] { got = queue.take(second); });
    queue.complete(first);
    waiting.join();
    REQUIRE_FALSE(got);
}
