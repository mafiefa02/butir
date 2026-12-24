#pragma once

#include "glyphs.hpp"
#include "page.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace butir::scanner {

inline constexpr std::size_t kMostOptions = 6;
// How far a mark may be out of line with its row or column, in mark sizes.
inline constexpr double kAlignment = 0.35;

// How well something reads as A, B, C and so on. 1 is perfect.
using LetterMatches = std::array<double, kMostOptions>;

// One way to read the letter of a column.
struct Reading {
  LetterMatches matches{};
  GlyphPatch shape;
  // How alike the column's marks are. The digits 0 to 9 below each other score low.
  double sameness = 0;
};

// Marks that stand under each other. Rows may be missing in between.
struct Column {
  std::vector<Point> marks;
  double x = 0;
  double width = 0;
  double height = 0;
  // The usual look of one mark, without what students wrote.
  Raster<std::uint8_t> look;
  // The letter as the mark itself, inside a bubble or square, and once above the column.
  std::optional<Reading> plain;
  std::optional<Reading> framed;
  std::optional<Reading> header;

  double size() const { return std::max(width, height); }
};

// The usual look of the page around some places, in a window around each.
Raster<std::uint8_t> typicalLook(const Page& page, const std::vector<Point>& centers, int width,
                                 int height);

// The letter or digit in one bubble or square, or the mark itself if it is a letter.
GlyphPatch readMark(const Page& page, const Mark& mark);

std::vector<Column> findColumns(const Page& page);

// Reads the letter of a column whose marks and size are known.
void readColumn(const Page& page, Column& column);

bool shareRows(const Column& a, const Column& b);

}
