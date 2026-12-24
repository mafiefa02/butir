#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

// Shared by the app and the computer tools, so that both see the same pixels.
namespace butir::bridge {

// Rows of red, green and blue bytes without gaps.
struct Pixels {
  int width;
  int height;
  std::vector<std::uint8_t> values;
};

// Decodes a JPEG or PNG and turns it upright by its EXIF orientation. Throws
// std::runtime_error for anything else, which includes HEIC.
Pixels decodePhoto(std::span<const std::uint8_t> bytes);

std::vector<std::uint8_t> readFile(const std::filesystem::path& path);

// The core's results depend on this exact formula. The decoder's own gray output differs a
// little, and that turned an unsure layout into a found one on a test sheet.
inline std::uint8_t grayOf(const std::uint8_t* color) {
  return static_cast<std::uint8_t>((77 * color[0] + 150 * color[1] + 29 * color[2] + 128) >> 8);
}

}
