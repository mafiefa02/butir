#pragma once

#include "layout_file.hpp"
#include "photo.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace butir::tools {

std::string_view nameOf(Condition condition);
std::optional<Condition> conditionNamed(std::string_view name);

// A photo of a made-up page and the truth about it.
struct Sheet {
  ColorImage photo;
  int jpegQuality;
  LayoutFile truth;
};

// Makes sheet number `index` of a series. The styles, conditions and marks take turns, so
// that a long series has an equal share of every combination.
Sheet makeSheet(std::uint64_t seed, int index);

}
