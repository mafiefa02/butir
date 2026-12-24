#include "page.hpp"

#include "image.hpp"

#include <algorithm>
#include <utility>

namespace butir::scanner {

namespace {

// Shares of the long side of the sheet.
constexpr double kShortestRule = 0.035;
constexpr double kThickestRule = 0.004;
constexpr double kLargestMark = 0.05;

// Makes the rules and their blurred edges as bright as paper. Other ink stays.
void eraseRules(Page& page) {
  for (int y = 0; y < page.ink.height; ++y) {
    for (int x = 0; x < page.ink.width; ++x) {
      if (page.rules.horizontal.at(x, y) == 0 && page.rules.vertical.at(x, y) == 0) continue;
      for (int near = std::max(0, y - 1); near <= std::min(page.ink.height - 1, y + 1); ++near) {
        for (int at = std::max(0, x - 1); at <= std::min(page.ink.width - 1, x + 1); ++at) {
          if (page.ink.at(at, near) == 0) page.darkness.at(at, near) = 0;
        }
      }
    }
  }
}

void findShapes(Page& page) {
  const double longSide = std::max(page.darkness.width, page.darkness.height);
  page.components = findComponents(page.ink);
  page.marks = findMarks(page.components, longSide * kLargestMark);
  page.lattices = findLattices(page.marks);
}

}

Page readPage(Raster<std::uint8_t> darkness, double threshold) {
  Page page;
  page.darkness = std::move(darkness);
  page.threshold = threshold;
  const double longSide = std::max(page.darkness.width, page.darkness.height);
  Raster<std::uint8_t> ink(page.darkness.width, page.darkness.height);
  std::transform(page.darkness.pixels.begin(), page.darkness.pixels.end(), ink.pixels.begin(),
                 [threshold](std::uint8_t value) { return value > threshold ? 1 : 0; });
  page.rules = findRules(ink, static_cast<int>(longSide * kShortestRule),
                         std::max(2, static_cast<int>(longSide * kThickestRule)));
  page.ink = withoutRules(ink, page.rules);
  eraseRules(page);
  findShapes(page);
  return page;
}

Page turnPage(const Page& page) {
  Page turned;
  turned.darkness = rotateQuarter(page.darkness);
  turned.threshold = page.threshold;
  turned.rules = {rotateQuarter(page.rules.vertical), rotateQuarter(page.rules.horizontal)};
  turned.ink = rotateQuarter(page.ink);
  findShapes(turned);
  return turned;
}

}
