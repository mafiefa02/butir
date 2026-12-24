#pragma once

#include "blocks.hpp"
#include "page.hpp"

#include <vector>

namespace butir::scanner {

struct Numbering {
  // One number per row of every block.
  std::vector<std::vector<int>> numbers;
  // True if the printed numbers agree with this order and with no other.
  bool confirmed = false;
  // The share of rows with something that looks like a number beside them.
  double numberedShare = 0;
  // True if the printed numbers go on below the last question, beside something other than
  // lines to write on.
  bool goesOn = false;
};

// Works out how the questions are numbered from the printed numbers left of the rows.
// The numbers are read together, because one blurred number alone proves little. Rows at the
// end of a block that turn out to be text are removed.
Numbering numberRows(const Page& page, std::vector<Block>& blocks);

}
