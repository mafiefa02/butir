#include "photo_file.hpp"

#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

// Static, because another library in the app may carry its own copy.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "stb_image.h"

namespace butir::bridge {

namespace {

// The EXIF orientation of a JPEG, from 1 to 8. 1 is upright, and also the answer for a
// file without one.
int orientationOf(std::span<const std::uint8_t> bytes) {
  constexpr std::uint16_t kOrientationTag = 0x0112;
  if (bytes.size() < 4 || bytes[0] != 0xFF || bytes[1] != 0xD8) return 1;

  std::size_t segment = 2;
  while (segment + 4 <= bytes.size() && bytes[segment] == 0xFF && bytes[segment + 1] != 0xDA) {
    const std::size_t length = bytes[segment + 2] * 256u + bytes[segment + 3];
    const std::size_t end = segment + 2 + length;
    const std::size_t tiff = segment + 10;
    if (length < 2 || end > bytes.size()) return 1;
    if (bytes[segment + 1] == 0xE1 && tiff + 8 <= end &&
        std::memcmp(&bytes[segment + 4], "Exif\0\0", 6) == 0) {
      const bool littleEndian = bytes[tiff] == 'I';
      const auto read = [&](std::size_t offset, int size) -> std::optional<std::uint32_t> {
        if (offset > end - tiff || static_cast<std::size_t>(size) > end - tiff - offset) return {};
        std::uint32_t value = 0;
        for (int i = 0; i < size; ++i) {
          const std::size_t index = tiff + offset + static_cast<std::size_t>(littleEndian ? size - 1 - i : i);
          value = value << 8 | bytes[index];
        }
        return value;
      };
      const std::size_t directory = read(4, 4).value_or(0);
      const std::uint32_t count = read(directory, 2).value_or(0);
      for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t entry = directory + 2 + 12 * std::size_t{i};
        if (read(entry, 2) != kOrientationTag) continue;
        const std::uint32_t value = read(entry + 8, 2).value_or(1);
        return value >= 1 && value <= 8 ? static_cast<int>(value) : 1;
      }
      return 1;
    }
    segment = end;
  }
  return 1;
}

Pixels turnUpright(Pixels stored, int orientation) {
  if (orientation == 1) return stored;
  const bool swapsSides = orientation >= 5;
  Pixels upright{swapsSides ? stored.height : stored.width, swapsSides ? stored.width : stored.height, {}};
  upright.values.reserve(stored.values.size());
  const int right = stored.width - 1;
  const int bottom = stored.height - 1;
  for (int y = 0; y < upright.height; ++y) {
    for (int x = 0; x < upright.width; ++x) {
      const auto [fromX, fromY] = [&]() -> std::pair<int, int> {
        switch (orientation) {
          case 2: return {right - x, y};
          case 3: return {right - x, bottom - y};
          case 4: return {x, bottom - y};
          case 5: return {y, x};
          case 6: return {y, bottom - x};
          case 7: return {right - y, bottom - x};
          default: return {right - y, x};
        }
      }();
      const std::size_t index = static_cast<std::size_t>(fromY) * static_cast<std::size_t>(stored.width) +
                                static_cast<std::size_t>(fromX);
      const auto pixel = stored.values.begin() + static_cast<std::ptrdiff_t>(3 * index);
      upright.values.insert(upright.values.end(), pixel, pixel + 3);
    }
  }
  return upright;
}

}

Pixels decodePhoto(std::span<const std::uint8_t> bytes) {
  int width = 0;
  int height = 0;
  int storedChannels = 0;
  const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels{
      stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height, &storedChannels, 3),
      &stbi_image_free};
  if (pixels == nullptr) {
    throw std::runtime_error(std::string{"not a readable JPEG or PNG ("} + stbi_failure_reason() + ")");
  }
  const std::size_t size = 3 * static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
  return turnUpright({width, height, {pixels.get(), pixels.get() + size}}, orientationOf(bytes));
}

std::vector<std::uint8_t> readFile(const std::filesystem::path& path) {
  if (!std::filesystem::exists(path)) throw std::runtime_error("The file " + path.string() + " does not exist");
  std::ifstream input{path, std::ios::binary};
  if (!input || std::filesystem::is_directory(path)) {
    throw std::runtime_error("The file " + path.string() + " cannot be opened");
  }
  return {std::istreambuf_iterator<char>{input}, {}};
}

}
