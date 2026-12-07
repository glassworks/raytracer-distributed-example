#include "farm/tiles.h"

#include <algorithm>
#include <cmath>

std::vector<Tile> splitIntoTiles(int width, int height, int count) {
    double area = static_cast<double>(width) * height / std::max(count, 1);
    int side = std::max(1, static_cast<int>(std::lround(std::sqrt(area))));

    std::vector<Tile> tiles;
    for (int y = 0; y < height; y += side) {
        for (int x = 0; x < width; x += side) {
            int id = static_cast<int>(tiles.size());
            tiles.push_back({id, x, y, std::min(side, width - x), std::min(side, height - y)});
        }
    }
    return tiles;
}
