#pragma once

#include "butir/layout.hpp"

#include <filesystem>
#include <iosfwd>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace butir::tools {

// Marks a file that a program wrote and nobody has corrected yet.
inline constexpr std::string_view kScannerTag = "result";

// What the student did in one question. The numbers count options from 0.
struct QuestionMarks {
  std::vector<int> marked;
  std::vector<int> struckOut;

  bool operator==(const QuestionMarks&) const = default;
};

// In the order of the layout.
struct SheetMarks {
  std::vector<QuestionMarks> questions;
  // The digits that are marked in each column of each grid.
  std::vector<std::vector<std::vector<int>>> numberGrids;

  bool operator==(const SheetMarks&) const = default;
};

// A layout saved as text, so that a person can correct it by hand:
//
//   butir-layout 1
//   image 1800 2400
//   tag style=bubbles
//   question 1
//   option 210.00 640.00 252.00 640.00 252.00 682.00 210.00 682.00
//   marked 2
//   struck-out 0
//   writing-field 400.00 180.00 900.00 180.00 900.00 240.00 400.00 240.00
//   number-grid 2
//   digit 1200.00 200.00 ...
//   marked-digit 0 7
//
// The eight numbers are the corners x y, clockwise from the printed top left. Options
// follow their question, A first. A number-grid is followed by the digits 0 to 9 of the
// first column, then those of the next column. A page that is not an answer sheet has the
// line "no-layout" instead. The words marked and struck-out follow the options of a
// question, and count from 0. A marked-digit has a column and a digit, and follows its grid. Empty lines and lines that start with # are skipped.
struct LayoutFile {
  int imageWidth;
  int imageHeight;
  std::map<std::string, std::string> tags;
  std::optional<scanner::Layout> layout;
  // As many entries as the layout has, or none if nobody wrote down the marks.
  SheetMarks marks;
};

void writeLayoutFile(std::ostream& output, const LayoutFile& file);
void writeLayoutFile(const std::filesystem::path& path, const LayoutFile& file);

// Both throw std::runtime_error with the line number of the first mistake.
LayoutFile readLayoutFile(std::istream& input);
LayoutFile readLayoutFile(const std::filesystem::path& path);

}
