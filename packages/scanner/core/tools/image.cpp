#include "image.hpp"

#include <stdexcept>
#include <utility>

namespace butir::tools {

ColorImage::ColorImage(int width, int height, Color fill) : width{width}, height{height} {
  pixels.resize(3 * static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
  for (std::size_t i = 0; i < pixels.size(); i += 3) {
    pixels[i] = fill.red;
    pixels[i + 1] = fill.green;
    pixels[i + 2] = fill.blue;
  }
}

ColorImage::ColorImage(int width, int height, std::vector<std::uint8_t> pixels)
    : width{width}, height{height}, pixels{std::move(pixels)} {
  if (this->pixels.size() != 3 * static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {
    throw std::logic_error("The pixels do not match the image size");
  }
}

GrayImage toGray(const ColorImage& image) {
  GrayImage gray{image.width, image.height, std::vector<std::uint8_t>(image.pixels.size() / 3)};
  for (std::size_t i = 0; i < gray.pixels.size(); ++i) {
    const std::uint8_t* color = &image.pixels[3 * i];
    gray.pixels[i] =
        static_cast<std::uint8_t>((77 * color[0] + 150 * color[1] + 29 * color[2] + 128) >> 8);
  }
  return gray;
}

}
