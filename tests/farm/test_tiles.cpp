#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "farm/tiles.h"

TEST_CASE("800 by 600 in 300 tiles makes squares of 40", "[tiles]") {
    std::vector<Tile> tiles = splitIntoTiles(800, 600, 300);
    REQUIRE(tiles.size() == 300);
    // 800 / 40 = 20 tiles a row: the second row starts at tile 20.
    REQUIRE(tiles[1].x == 40);
    REQUIRE(tiles[20].x == 0);
    REQUIRE(tiles[20].y == 40);
    REQUIRE(tiles[299].x == 760);
    REQUIRE(tiles[299].y == 560);
    for (const Tile& tile : tiles) {
        REQUIRE(tile.width == 40);
        REQUIRE(tile.height == 40);
    }
}

TEST_CASE("Tiles cover every pixel once, narrower at the edges", "[tiles]") {
    const int width = 101;
    const int height = 53;
    // √(101 × 53 ÷ 7) ≈ 27.7: squares of 28, 4 columns and 2 rows.
    std::vector<Tile> tiles = splitIntoTiles(width, height, 7);
    REQUIRE(tiles.size() == 8);
    REQUIRE(tiles[3].width == 101 - 3 * 28);
    REQUIRE(tiles[4].height == 53 - 28);

    std::vector<int> covered(width * height, 0);
    for (std::size_t i = 0; i < tiles.size(); i++) {
        REQUIRE(tiles[i].id == static_cast<int>(i));
        for (int y = tiles[i].y; y < tiles[i].y + tiles[i].height; y++) {
            for (int x = tiles[i].x; x < tiles[i].x + tiles[i].width; x++) {
                covered[y * width + x]++;
            }
        }
    }
    for (int count : covered) {
        REQUIRE(count == 1);
    }
}

TEST_CASE("More tiles than pixels makes one tile per pixel", "[tiles]") {
    REQUIRE(splitIntoTiles(3, 2, 100).size() == 6);
}
