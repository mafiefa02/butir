#pragma once

#include "blocks.hpp"
#include "letters.hpp"
#include "page.hpp"

namespace butir::scanner {

// The printed mark at a place, if its size is about right.
const Mark* findMarkNear(const Page& page, Point place, double width, double height);

// Finds all rows that belong to a run of letters. `rowStep` is the step in the other blocks
// of the sheet, or 0 if this is the first one.
Block buildBlock(const Page& page, const LetterRun& run, double rowStep);

}
