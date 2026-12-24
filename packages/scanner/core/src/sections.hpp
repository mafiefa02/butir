#pragma once

#include "butir/layout.hpp"

#include <cstddef>
#include <vector>

namespace butir::scanner {

// Questions with equal steps between their options, printed under each other. The members
// are places in the list of questions, from top to bottom.
struct Section {
  std::vector<std::size_t> questions;
  double optionStep = 0;
  // The smallest and the largest step from one question to the next. 0 for a single question.
  double rowStep = 0;
  double widestRowStep = 0;
};

// The layout must be upright, as in a SavedLayout.
std::vector<Section> findSections(const std::vector<Question>& questions);

}
