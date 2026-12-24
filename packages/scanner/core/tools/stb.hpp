#pragma once

#include "image.hpp"

#include <cstdint>
#include <vector>

namespace butir::tools {

// The pixels as stored in the file, before the EXIF orientation.
ColorImage decodeStoredPixels(const std::vector<std::uint8_t>& bytes);

}
