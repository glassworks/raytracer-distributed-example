#pragma once

#include <string>
#include <vector>

// An image in memory: 8-bit red, green and blue, row by row from the top left.
class Image {
  public:
    // A black image.
    Image(int width, int height);

    // Reads a PNG. Throws std::runtime_error if it can't.
    static Image load(const std::string& path);
    // Writes a PNG. Throws std::runtime_error if it can't.
    void save(const std::string& path) const;

    int width() const;
    int height() const;

    // The pixels of a rectangle, row by row, 3 bytes per pixel.
    std::vector<unsigned char> copy(int x, int y, int width, int height) const;
    // Puts back the pixels of a rectangle, laid out as copy() gives them.
    void paste(int x, int y, int width, int height, const std::vector<unsigned char>& pixels);

  private:
    int _width;
    int _height;
    std::vector<unsigned char> _pixels;
};
