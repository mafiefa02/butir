#pragma once

#include "geometry.hpp"
#include "raster.hpp"

#include <cstdint>
#include <vector>

namespace butir::scanner {

// Ink pixels that touch each other, also at corners.
struct Component {
  Rect box;
};

std::vector<Component> findComponents(const Raster<std::uint8_t>& ink);

// A long thin stroke that runs along x or y, such as a table border.
struct RuleMaps {
  Raster<std::uint8_t> horizontal;
  Raster<std::uint8_t> vertical;
};

// Finds rules that are at least `length` long and at most `thickness` thick.
RuleMaps findRules(const Raster<std::uint8_t>& ink, int length, int thickness);

Raster<std::uint8_t> withoutRules(const Raster<std::uint8_t>& ink, const RuleMaps& rules);

}
