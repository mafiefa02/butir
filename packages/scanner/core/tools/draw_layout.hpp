#pragma once

#include "image.hpp"

#include <optional>
#include <string>
#include <vector>

namespace butir::tools {

enum class Verdict { kFound, kUnsure, kNotFound };

struct Banner {
  Verdict verdict;
  std::vector<std::string> lines;
};

// The photo with the layout drawn on it, under a banner. The banner is added above the
// photo, so it hides nothing. Boxes are dashed when the verdict is unsure.
ColorImage drawLayout(const ColorImage& photo, const scanner::Layout& layout, const Banner& banner);

// What a detection says, in plain words.
Banner describeDetection(const scanner::LayoutDetection& detection);

// The layout that was found or guessed. Empty when there is none.
scanner::Layout layoutOf(const scanner::LayoutDetection& detection);

}
