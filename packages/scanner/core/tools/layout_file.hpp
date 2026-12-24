#pragma once

#include "butir/layout.hpp"

#include <filesystem>
#include <iosfwd>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace butir::tools {

// Marks a file that a program wrote and nobody has corrected yet.
inline constexpr std::string_view kScannerTag = "result";

// A layout saved as text, so that a person can correct it by hand:
//
//   butir-layout 1
//   image 1800 2400
//   tag style=bubbles
//   question 1
//   option 210.00 640.00 252.00 640.00 252.00 682.00 210.00 682.00
//   writing-field 400.00 180.00 900.00 180.00 900.00 240.00 400.00 240.00
//   number-grid 2
//   digit 1200.00 200.00 ...
//
// The eight numbers are the corners x y, clockwise from the printed top left. Options
// follow their question, A first. A number-grid is followed by the digits 0 to 9 of the
// first column, then those of the next column. A page that is not an answer sheet has the
// line "no-layout" instead. Empty lines and lines that start with # are skipped.
struct LayoutFile {
  int imageWidth;
  int imageHeight;
  std::map<std::string, std::string> tags;
  std::optional<scanner::Layout> layout;
};

void writeLayoutFile(std::ostream& output, const LayoutFile& file);
void writeLayoutFile(const std::filesystem::path& path, const LayoutFile& file);

// Both throw std::runtime_error with the line number of the first mistake.
LayoutFile readLayoutFile(std::istream& input);
LayoutFile readLayoutFile(const std::filesystem::path& path);

}
