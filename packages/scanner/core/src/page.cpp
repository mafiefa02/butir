#include "page.hpp"

#include <algorithm>
#include <utility>

namespace butir::scanner {

namespace {

// Shares of the long side of the sheet.
constexpr double kShortestRule = 0.035;
constexpr double kThickestRule = 0.004;
constexpr double kLargestMark = 0.05;
// The flattened sheet may be this much larger than the photo.
constexpr double kLargestGrowth = 1.5;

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

FlatPage redraw(const InkImage& image, Homography straight) {
  const int width = image.darkness.width;
  const int height = image.darkness.height;
  // Makes room for the corners of the photo, which move apart when the sheet is flattened.
  Rect area{0, 0, 0, 0};
  for (const Point corner : {Point{0, 0}, Point{width + 0.0, 0}, Point{0, height + 0.0},
                             Point{width + 0.0, height + 0.0}}) {
    const Point moved = straight.apply(corner);
    area.left = std::min(area.left, std::max(moved.x, -kLargestGrowth * width / 2));
    area.right = std::max(area.right, std::min(moved.x, kLargestGrowth * width / 2));
    area.top = std::min(area.top, std::max(moved.y, -kLargestGrowth * height / 2));
    area.bottom = std::max(area.bottom, std::min(moved.y, kLargestGrowth * height / 2));
  }
  straight = straight.then(translation(-area.left, -area.top));
  return {readPage(warp(image.darkness, straight.inverse(), static_cast<int>(area.width()),
                        static_cast<int>(area.height())),
                   image.threshold()),
          straight};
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

FlatPage flattenPage(const InkImage& image) {
  const Page page = readPage(image.darkness, image.threshold());
  return redraw(image, straighten(page.marks, page.lattices, image.darkness.width, image.darkness.height));
}

FlatPage flattenPage(const InkImage& image, const std::vector<Chain>& known) {
  return redraw(image, straighten(known, image.darkness.width, image.darkness.height));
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
