#pragma once

#include "butir/reading.hpp"
#include "image.hpp"

#include <cstddef>
#include <vector>

namespace butir::scanner {

// One printed option or digit.
struct Place {
  // Its corners in the ink image.
  Box box;
  // Its middle on the flattened sheet, in widths of the box.
  Point position;
};

// What a pen drew on and around one place. The print is taken away. Lengths are shares, so 1
// is the whole line or ring.
struct Drawing {
  // How much ink there is in the middle, compared with solid black.
  double middle = 0;
  // The best slanted line through the middle, and the best ring around it.
  double line = 0;
  double ring = 0;
  // How much of the place and its edge is drawn on. A mark beside the middle counts here.
  double near = 0;
  // How far the middle of that ink is from the middle of the place, in box widths. The end of
  // a mark on the next place lies to one side.
  double offset = 0;
};

struct PenView {
  Drawing all;
  // The same without the strokes that belong to a place in another row.
  Drawing own;
  // True if one stroke, or strokes that touch, lie around the middle of this place.
  bool isCentered = false;
  // True if most of the ink here is part of marks on several places that touch.
  bool isJoined = false;
  // True if a place in another row has much more ink from the same stroke. Then this one may
  // only lie in its way.
  bool isOutdone = false;
  // True if a stroke lies between the places, and this place is the closest.
  bool hasStray = false;
  // The best pair of level lines that stick out on both sides, as when a mark is taken back.
  double strike = 0;
  // True if so few rows share the print around this place that marks could pass for print.
  bool isInShortBlock = false;
  // How much the light changes across this place. The edge of a shadow can look like a pen.
  double shade = 0;
  // How much this place looks like the others with the same print. 1 is the same.
  double print = 0;
};

// Places that have the same print, such as every A of the sheet.
struct PrintLook {
  Raster<std::uint8_t> print;
  // How dark the middle is. Marks on most of the places make it dark.
  double middle = 0;
};

struct PenTable {
  // One list for each row of places.
  std::vector<std::vector<PenView>> rows;
  // One for each option or digit.
  std::vector<PrintLook> looks;
  // How dark clean paper gets by chance, compared with solid black.
  double noise = 0;
};

// Each section lists its rows, from top to bottom, and each row lists its places. Places of
// one section and one option have the same surroundings. All rows come back in the same order.
PenTable viewPens(const InkImage& ink, const std::vector<std::vector<std::vector<Place>>>& sections);

// A small copy of the print in the box.
PrintShape shrinkPrint(const PrintLook& look);

// How much a place looks like the usual print of an option. 1 is the same.
double comparePrint(const InkImage& ink, const Box& place, const PrintLook& look);

}
