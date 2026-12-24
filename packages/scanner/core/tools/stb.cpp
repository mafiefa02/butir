#include "stb.hpp"

#include "font.hpp"
#include "image_file.hpp"

#include <cmath>
#include <fstream>
#include <iterator>
#include <stdexcept>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

namespace butir::tools {

ColorImage decodeStoredPixels(const std::vector<std::uint8_t>& bytes) {
  int width = 0;
  int height = 0;
  int channels = 0;
  stbi_uc* pixels = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width,
                                          &height, &channels, 3);
  if (pixels == nullptr) {
    throw std::runtime_error(std::string{"not a readable JPEG or PNG ("} + stbi_failure_reason() + ")");
  }
  std::vector<std::uint8_t> copy(pixels, pixels + 3 * static_cast<std::size_t>(width) * height);
  stbi_image_free(pixels);
  return {width, height, std::move(copy)};
}

std::vector<std::uint8_t> encodeJpeg(const ColorImage& image, int quality) {
  std::vector<std::uint8_t> bytes;
  const auto append = [](void* context, void* data, int size) {
    const auto* start = static_cast<const std::uint8_t*>(data);
    static_cast<std::vector<std::uint8_t>*>(context)->insert(
        static_cast<std::vector<std::uint8_t>*>(context)->end(), start, start + size);
  };
  if (!stbi_write_jpg_to_func(append, &bytes, image.width, image.height, 3, image.pixels.data(),
                              quality)) {
    throw std::runtime_error("The JPEG could not be made");
  }
  return bytes;
}

struct Font::Data {
  std::vector<std::uint8_t> file;
  stbtt_fontinfo info;
};

Font::Font(const std::string& path) : data_{std::make_unique<Data>()} {
  std::ifstream input{path, std::ios::binary};
  data_->file.assign(std::istreambuf_iterator<char>{input}, {});
  if (data_->file.empty() || !stbtt_InitFont(&data_->info, data_->file.data(), 0)) {
    throw std::runtime_error("Cannot read the font " + path);
  }
}

Font::~Font() = default;

double Font::capHeight(double size) const {
  int x0, y0, x1, y1;
  stbtt_GetCodepointBox(&data_->info, 'H', &x0, &y0, &x1, &y1);
  return y1 * stbtt_ScaleForMappingEmToPixels(&data_->info, static_cast<float>(size));
}

double Font::textWidth(std::string_view text, double size) const {
  long units = 0;
  for (const char character : text) {
    int advance, bearing;
    stbtt_GetCodepointHMetrics(&data_->info, static_cast<unsigned char>(character), &advance, &bearing);
    units += advance;
  }
  return units * static_cast<double>(stbtt_ScaleForMappingEmToPixels(&data_->info, static_cast<float>(size)));
}

double Font::inkCentre(char character, double size) const {
  int x0, y0, x1, y1;
  stbtt_GetCodepointBox(&data_->info, static_cast<unsigned char>(character), &x0, &y0, &x1, &y1);
  return (x0 + x1) / 2.0 * stbtt_ScaleForMappingEmToPixels(&data_->info, static_cast<float>(size));
}

Glyph Font::draw(char character, double size, double x, double y) const {
  const float scale = stbtt_ScaleForMappingEmToPixels(&data_->info, static_cast<float>(size));
  const double left = std::floor(x);
  const double top = std::floor(y);
  const auto shiftX = static_cast<float>(x - left);
  const auto shiftY = static_cast<float>(y - top);
  int x0, y0, x1, y1;
  stbtt_GetCodepointBitmapBoxSubpixel(&data_->info, static_cast<unsigned char>(character), scale, scale,
                                      shiftX, shiftY, &x0, &y0, &x1, &y1);
  Glyph glyph{static_cast<int>(left) + x0, static_cast<int>(top) + y0, x1 - x0, y1 - y0, {}};
  if (glyph.width <= 0 || glyph.height <= 0) return {glyph.left, glyph.top, 0, 0, {}};
  glyph.coverage.resize(static_cast<std::size_t>(glyph.width) * glyph.height);
  stbtt_MakeCodepointBitmapSubpixel(&data_->info, glyph.coverage.data(), glyph.width, glyph.height,
                                    glyph.width, scale, scale, shiftX, shiftY,
                                    static_cast<unsigned char>(character));
  return glyph;
}

}
