#pragma once

#include "geometry.hpp"
#include "raster.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace butir::scanner {

// A printed character stretched to a fixed grid, with its mean removed and its length
// set to 1, so that a dot product of two patches is their correlation.
struct GlyphPatch {
  std::array<float, 256> values{};
  double widthToHeight = 0;
};

GlyphPatch readGlyph(const Raster<std::uint8_t>& darkness, const Rect& box);

double correlate(const GlyphPatch& a, const GlyphPatch& b);

// How well the patch looks like the character in the closest known font. 1 is perfect.
double matchGlyph(const GlyphPatch& patch, char character);

// The same idea for a whole printed number, so that touching digits do no harm.
struct NumberPatch {
  std::array<float, 512> values{};
  double widthToHeight = 0;
};

NumberPatch readNumber(const Raster<std::uint8_t>& darkness, const Rect& box);

class NumberShapes {
 public:
  explicit NumberShapes(int highest);
  int highest() const { return static_cast<int>(shapes_.size()) - 1; }
  double match(const NumberPatch& patch, int number) const;

 private:
  std::vector<std::vector<NumberPatch>> shapes_;
};

}
