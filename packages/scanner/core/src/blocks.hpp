#pragma once

#include "geometry.hpp"
#include "page.hpp"

#include <vector>

namespace butir::scanner {

// A question number stands at most this many option steps left of option A.
inline constexpr double kNumberReach = 3;

// The printed place of one option.
struct Cell {
  Point center;
  // False if no printed mark was seen and the place is worked out from its neighbours.
  bool seen = false;
  // True if that mark is clear of pen marks, so that its place is exact.
  bool exact = false;
  // How much ink is here, compared with the usual printed mark. 0 is blank paper.
  double ink = 0;
};

struct Row {
  double y = 0;
  std::vector<Cell> cells;
};

// Rows of options that share their columns, such as questions 1 to 10.
struct Block {
  std::vector<Row> rows;
  // The size of the option boxes.
  double boxWidth = 0;
  double boxHeight = 0;
  // How tall the question numbers are, or the letters if the numbers were not found.
  double textHeight = 0;
  // From the right edge of the question numbers to the center of the first option.
  double numberGap = 0;
  // The distance between rows, and between the first two options.
  double rowStep = 0;
  double optionStep = 0;
  // True if there is print where one more option would be, and nothing explains it.
  bool openEnd = false;
};

struct AnswerBlocks {
  // The block that was read best comes first.
  std::vector<Block> blocks;
  // How far the letters match beyond what chance gives, summed over all rows.
  double evidence = 0;
};

// Only finds blocks that are printed upright on this page. Finds nothing if there is not
// more evidence than `leastEvidence`, such as that of the same page the other way up.
AnswerBlocks findBlocks(const Page& page, double leastEvidence);

}
