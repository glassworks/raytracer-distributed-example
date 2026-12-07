#include <catch2/catch_test_macros.hpp>

#include "protocol/messages.h"

TEST_CASE("HELLO says the group and the login", "[messages]") {
    REQUIRE(helloLine({"rayban", "alice"}) == "HELLO rayban alice\n");
    Hello hello;
    REQUIRE(parseHello("HELLO rayban alice", hello));
    REQUIRE(hello.group == "rayban");
    REQUIRE(hello.login == "alice");
}

TEST_CASE("A HELLO without both names, or with odd ones, is refused", "[messages]") {
    Hello hello;
    REQUIRE_FALSE(parseHello("HELLO rayban", hello));
    REQUIRE_FALSE(parseHello("HELLO ray ban alice", hello));
    REQUIRE_FALSE(parseHello("HI rayban alice", hello));
    REQUIRE_FALSE(parseHello("HELLO ray$ban alice", hello));
}

TEST_CASE("A TASK ends with the size of the pixels that follow", "[messages]") {
    // 40 × 40 pixels of 3 bytes: 4800.
    REQUIRE(taskLine({7, 280, 0, 40, 40, 1500}) == "TASK 7 280 0 40 40 1500 4800\n");
    TaskHeader task{};
    REQUIRE(parseTask("TASK 7 280 0 40 40 1500 4800", task));
    REQUIRE(task.id == 7);
    REQUIRE(task.x == 280);
    REQUIRE(task.width == 40);
    REQUIRE(task.waitMs == 1500);
}

TEST_CASE("A TASK whose size isn't its tile's is refused", "[messages]") {
    TaskHeader task{};
    REQUIRE_FALSE(parseTask("TASK 7 280 0 40 40 1500 4799", task));
    REQUIRE_FALSE(parseTask("TASK -7 280 0 40 40 1500 4800", task));
    REQUIRE_FALSE(parseTask("TASK 7 280 0 0 40 1500 0", task));
    REQUIRE_FALSE(parseTask("TASK 7 280 0 40 40 1500 4800 extra", task));
}

TEST_CASE("RESULT says which tile, and its size", "[messages]") {
    REQUIRE(resultLine({7, 4800}) == "RESULT 7 4800\n");
    ResultHeader result{};
    REQUIRE(parseResult("RESULT 7 4800", result));
    REQUIRE(result.id == 7);
    REQUIRE(result.bytes == 4800);
    REQUIRE_FALSE(parseResult("RESULT 7", result));
    REQUIRE_FALSE(parseResult("RESULT 7 999999999999", result));
}
