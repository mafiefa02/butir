#pragma once

#include "page.hpp"

#include <array>
#include <vector>

namespace butir::scanner {

// The digits 0 to 9 below each other, once per digit of the student number.
struct DigitGrid {
  std::vector<std::array<Rect, 10>> columns;
  // False if the columns stand at uneven steps, so that one may be missing or wrong.
  bool isEven = true;

  Rect area() const;
};

std::vector<DigitGrid> findDigitGrids(const Page& page);

}
