#include "parallel.hpp"
#include "score.hpp"
#include "sheet.hpp"

#include <iostream>
#include <vector>

using namespace butir::tools;

// Reads 40 made-up photos. No wrong layout may come back as sure, and most must be right.
int main() {
  constexpr int kSheets = 40;
  constexpr std::uint64_t kSeed = 7;
  constexpr int kFewestRight = 24;
  std::vector<SheetScore> scores(kSheets);
  runInParallel(kSheets, [&](int index) {
    const Sheet sheet = makeSheet(kSeed, index);
    const GrayImage gray = toGray(sheet.photo);
    scores[static_cast<std::size_t>(index)] =
        scoreSheet(sheet.truth, butir::scanner::detectLayout(gray.view()));
  });

  int mistakes = 0;
  int right = 0;
  for (std::size_t i = 0; i < scores.size(); ++i) {
    if (scores[i].outcome == Outcome::kRight) ++right;
    if (scores[i].outcome != Outcome::kWrongWithoutFlag) continue;
    ++mistakes;
    std::cerr << "Sheet " << i + 1 << " of seed " << kSeed << " is wrong without a flag: " << scores[i].reason << '\n';
  }
  std::cout << right << " of " << kSheets << " are right\n";
  return mistakes == 0 && right >= kFewestRight ? 0 : 1;
}
