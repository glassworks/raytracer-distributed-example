#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "image/image.h"

namespace {

// A 4 × 3 image whose bytes are 0, 1, 2, ... 35.
Image counting() {
    Image image(4, 3);
    std::vector<unsigned char> pixels;
    for (int i = 0; i < 4 * 3 * 3; i++) {
        pixels.push_back(static_cast<unsigned char>(i));
    }
    image.paste(0, 0, 4, 3, pixels);
    return image;
}

} // namespace

TEST_CASE("A tile's pixels are copied row by row", "[image]") {
    // The 2 × 2 square at (1, 1): pixels 5 and 6 of row 1, then 9 and 10 of row 2.
    std::vector<unsigned char> expected = {15, 16, 17, 18, 19, 20, 27, 28, 29, 30, 31, 32};
    REQUIRE(counting().copy(1, 1, 2, 2) == expected);
}

TEST_CASE("A tile pasted goes back where it was copied from", "[image]") {
    Image source = counting();
    Image copy(4, 3);
    copy.paste(1, 1, 2, 2, source.copy(1, 1, 2, 2));
    REQUIRE(copy.copy(1, 1, 2, 2) == source.copy(1, 1, 2, 2));
    REQUIRE(copy.copy(0, 0, 1, 1) == std::vector<unsigned char>{0, 0, 0});
}

TEST_CASE("A rectangle outside the image is refused", "[image]") {
    REQUIRE_THROWS(counting().copy(3, 0, 2, 1));
    REQUIRE_THROWS(Image(4, 3).paste(0, 0, 2, 2, {1, 2, 3}));
}

TEST_CASE("An image saved as PNG reads back the same", "[image]") {
    counting().save("test_image.png");
    REQUIRE(Image::load("test_image.png").copy(0, 0, 4, 3) == counting().copy(0, 0, 4, 3));
}
