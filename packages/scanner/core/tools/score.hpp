#pragma once

#include "layout_file.hpp"

#include <string>
#include <string_view>

namespace butir::tools {

enum class Outcome { kRight, kRightButUnsure, kWrongButFlagged, kNotFound, kWrongWithoutFlag };

std::string_view describe(Outcome outcome);

// What the photo shows. Only a readable sheet has answers that must be found.
enum class PageKind { kReadableSheet, kCutOffSheet, kOtherPage };

// The identity is scored apart from the outcome.
struct IdentityScore {
  int fieldsFound = 0;
  int fieldsMissed = 0;
  int fieldsExtra = 0;
  int gridsFound = 0;
  int gridsMissed = 0;
  int gridsExtra = 0;
};

struct SheetScore {
  PageKind page;
  Outcome outcome;
  // Why the answers are not right. Empty when they are.
  std::string reason;
  IdentityScore identity;
};

// On a cut-off sheet and on a page that is not an answer sheet, the only mistake without a
// flag is LayoutFound. There, "not found" is right.
SheetScore scoreSheet(const LayoutFile& truth, const scanner::LayoutDetection& detection);

}
