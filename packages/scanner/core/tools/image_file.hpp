#pragma once

#include "image.hpp"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace butir::tools {

// Reads JPEG and PNG, turned upright by the EXIF orientation. On macOS it also reads HEIC.
// Throws std::runtime_error with a message for the user.
ColorImage readImage(const std::filesystem::path& path);
ColorImage decodeImage(const std::vector<std::uint8_t>& bytes);

std::vector<std::uint8_t> encodeJpeg(const ColorImage& image, int quality);
void writeJpeg(const std::filesystem::path& path, const ColorImage& image, int quality);

}
