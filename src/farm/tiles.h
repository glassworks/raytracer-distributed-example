#pragma once

#include <vector>

// A square of the image: the work of one task.
struct Tile {
    int id;
    int x;
    int y;
    int width;
    int height;
};

// Splits an image into about `count` squares, left to right, then top to
// bottom. Their side is round(√(width × height ÷ count)), so 800 × 600 in
// 300 makes squares of 40. The last column and row may be narrower.
std::vector<Tile> splitIntoTiles(int width, int height, int count);
