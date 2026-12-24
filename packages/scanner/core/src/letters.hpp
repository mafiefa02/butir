#pragma once

#include "columns.hpp"
#include "page.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace butir::scanner {

// Marks of one column that are less alike than this are not one letter.
inline constexpr double kRepeatedLetter = 0.8;
// The share of rows with a printed mark that makes a column real.
inline constexpr double kFilledColumn = 0.5;
inline constexpr double kSureLetter = 0.75;
// Two columns that look this much alike are the same shape, such as two empty bubbles.
inline constexpr double kSameShape = 0.9;

// Where the letter of an option is printed: alone, in a bubble or square, or once above a
// column of empty bubbles.
enum class LetterPlace { kPlain, kFramed, kHeader };

const std::optional<Reading>& readingAt(const Column& column, LetterPlace place);

// How well a column reads as a letter, or 0 if its marks are not one letter.
double matchAt(const Column& column, LetterPlace place, std::size_t letter);

struct Probe {
  Column column;
  // The share of rows where a printed mark was seen.
  double filled = 0;
};

// Looks for marks one step beside a known column, on the same rows, without reading them.
Probe locateBeside(const Page& page, const Column& known, double step);

Probe probeBeside(const Page& page, const Column& known, double step);

// Columns next to each other that read A, B, C and so on.
struct LetterRun {
  std::vector<Column> columns;
  LetterPlace place;
  double evidence = 0;
  double match = 0;
  // True if the next column could be one more option that did not read well.
  bool openEnd = false;
};

// Finds the runs on a page and settles on one number of options for all of them.
std::vector<LetterRun> findLetterRuns(const Page& page, const std::vector<Column>& columns);

}
