#include "image/image.h"

#include <algorithm>
#include <stdexcept>

#include "lodepng.h"

namespace {

// Throws if a rectangle isn't inside the image.
void checkInside(int x, int y, int width, int height, int imageWidth, int imageHeight) {
    if (x < 0 || y < 0 || width < 0 || height < 0 || x + width > imageWidth ||
        y + height > imageHeight) {
        throw std::invalid_argument("rectangle outside the image");
    }
}

} // namespace

Image::Image(int width, int height)
    : _width(width), _height(height), _pixels(static_cast<std::size_t>(width) * height * 3, 0) {}

Image Image::load(const std::string& path) {
    std::vector<unsigned char> pixels;
    unsigned width = 0;
    unsigned height = 0;
    unsigned error = lodepng::decode(pixels, width, height, path, LCT_RGB, 8);
    if (error != 0) {
        throw std::runtime_error("can't read " + path + ": " + lodepng_error_text(error));
    }
    Image image(static_cast<int>(width), static_cast<int>(height));
    image._pixels = pixels;
    return image;
}

void Image::save(const std::string& path) const {
    unsigned error = lodepng::encode(path, _pixels, _width, _height, LCT_RGB, 8);
    if (error != 0) {
        throw std::runtime_error("can't write " + path + ": " + lodepng_error_text(error));
    }
}

int Image::width() const { return _width; }

int Image::height() const { return _height; }

std::vector<unsigned char> Image::copy(int x, int y, int width, int height) const {
    checkInside(x, y, width, height, _width, _height);
    std::vector<unsigned char> pixels;
    pixels.reserve(static_cast<std::size_t>(width) * height * 3);
    for (int row = y; row < y + height; row++) {
        std::size_t start = (static_cast<std::size_t>(row) * _width + x) * 3;
        pixels.insert(pixels.end(), _pixels.begin() + start, _pixels.begin() + start + width * 3);
    }
    return pixels;
}

void Image::paste(int x, int y, int width, int height, const std::vector<unsigned char>& pixels) {
    checkInside(x, y, width, height, _width, _height);
    if (pixels.size() != static_cast<std::size_t>(width) * height * 3) {
        throw std::invalid_argument("not as many pixels as the rectangle has");
    }
    for (int row = 0; row < height; row++) {
        std::size_t from = static_cast<std::size_t>(row) * width * 3;
        std::size_t to = (static_cast<std::size_t>(y + row) * _width + x) * 3;
        std::copy(pixels.begin() + from, pixels.begin() + from + width * 3, _pixels.begin() + to);
    }
}
