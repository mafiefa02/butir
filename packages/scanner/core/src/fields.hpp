#pragma once

#include "blocks.hpp"
#include "grids.hpp"
#include "page.hpp"

#include <vector>

namespace butir::scanner {

// A blank to write in. The bottom corners lie on the printed line, which may slope a
// little where the paper bends.
struct WritingBlank {
  Point left;
  Point right;
  double height;
};

// Finds dotted lines, solid lines and table cells with a printed label on their left.
// Lines for essay answers have no label, or only a number.
std::vector<WritingBlank> findWritingBlanks(const Page& page, const std::vector<Block>& blocks,
                                            const std::vector<DigitGrid>& grids);

}
