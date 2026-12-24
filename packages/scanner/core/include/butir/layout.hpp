#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>
#include <vector>

namespace butir::scanner {

// A grayscale photo that the caller owns. 0 is black and 255 is white.
struct GrayImageView {
  const std::uint8_t* pixels;
  int width;
  int height;
  std::ptrdiff_t bytesPerRow;
};

// A position in the photo, in pixels. (0, 0) is the outer corner of the first pixel.
struct Point {
  double x;
  double y;
};

// The corners run clockwise as printed on the sheet, from the printed top left. A box
// from a tilted photo is not a rectangle, and the corner order says which way is up.
struct Box {
  std::array<Point, 4> corners;
};

// Options are in printed order, so the first one is A. A box covers the printed bubble or
// square. A letter without one gets a square 1.6 times as wide as the letter is tall.
struct Question {
  int number;
  std::vector<Box> options;
};

// A blank to write in, such as the name. The bottom edge lies on the printed line. The
// scanner cannot read labels, so it does not know which field is the name.
struct WritingField {
  Box area;
};

// A student number that is filled in as marks, with one column per digit of the number.
// The boxes in a column are the digits 0 to 9.
struct NumberGrid {
  std::vector<std::array<Box, 10>> columns;
};

struct Layout {
  std::vector<Question> questions;
  std::vector<WritingField> writingFields;
  std::vector<NumberGrid> numberGrids;
};

enum class Doubt {
  kAnswersMayBeCutOff,
  kOptionLettersUnclear,
  kQuestionNumbersUnclear,
  kSomeMarksNotFound,
  kSomeOptionsLeftOut,
  kNumberGridUnclear,
  kNoIdentityFields,
};

enum class NoLayoutReason {
  kPhotoTooSmall,
  kPhotoUnclear,
  kNoAnswerGrid,
};

// The questions, the options and the number grids that it has are certain. The writing fields
// are only suggestions.
struct LayoutFound {
  Layout layout;
};

// The layout is a guess. Never use it before a person has checked it.
struct LayoutUnsure {
  Layout guess;
  std::vector<Doubt> doubts;
};

struct LayoutNotFound {
  NoLayoutReason reason;
};

using LayoutDetection = std::variant<LayoutFound, LayoutUnsure, LayoutNotFound>;

LayoutDetection detectLayout(const GrayImageView& photo);

std::string_view describe(Doubt doubt) noexcept;
std::string_view describe(NoLayoutReason reason) noexcept;

}
