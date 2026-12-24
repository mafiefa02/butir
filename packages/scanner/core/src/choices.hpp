#pragma once

#include "butir/reading.hpp"
#include "pen.hpp"

#include <vector>

namespace butir::scanner {

struct ReadChoices {
  std::vector<Choice> choices;
  // True if some marks are so faint that others may not show at all.
  bool mayMissMarks = false;
};

// Reads every row of a table: the options of a question, or the digits of one column.
ReadChoices readChoices(const PenTable& table);

}
