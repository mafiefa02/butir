#pragma once

#include "butir/layout.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace butir::tools {

struct Color {
  std::uint8_t red;
  std::uint8_t green;
  std::uint8_t blue;
};

struct ColorImage {
  int width;
  int height;
  std::vector<std::uint8_t> pixels;

  ColorImage(int width, int height, Color fill);
  ColorImage(int width, int height, std::vector<std::uint8_t> pixels);

  std::uint8_t* at(int x, int y) {
    return &pixels[3 * (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                        static_cast<std::size_t>(x))];
  }
  const std::uint8_t* at(int x, int y) const { return const_cast<ColorImage*>(this)->at(x, y); }
};

struct GrayImage {
  int width;
  int height;
  std::vector<std::uint8_t> pixels;

  scanner::GrayImageView view() const { return {pixels.data(), width, height, width}; }
};

GrayImage toGray(const ColorImage& image);

}
