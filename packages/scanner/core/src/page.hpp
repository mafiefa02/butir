#pragma once

#include "components.hpp"
#include "geometry.hpp"
#include "image.hpp"
#include "lattice.hpp"
#include "raster.hpp"

#include <cstdint>
#include <vector>

namespace butir::scanner {

// Everything printed on one image of the sheet, before anyone knows what it means.
struct Page {
  Raster<std::uint8_t> darkness;
  double threshold = 0;
  RuleMaps rules;
  // The ink without the rules.
  Raster<std::uint8_t> ink;
  std::vector<Component> components;
  std::vector<Mark> marks;
  std::vector<Lattice> lattices;
};

Page readPage(Raster<std::uint8_t> darkness, double threshold);

// A page redrawn so that rows of marks are level and columns upright. Which side is up stays
// unknown.
struct FlatPage {
  Page page;
  Homography fromImage;
};

FlatPage flattenPage(const InkImage& image);

// The same, when some rows and columns on the image are already known.
FlatPage flattenPage(const InkImage& image, const std::vector<Chain>& known);

// The same page after a quarter turn clockwise.
Page turnPage(const Page& page);

}
