#include "choices.hpp"

#include "geometry.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>

namespace butir::scanner {

namespace {

// All limits come from the made-up sheets of score_readings. Ink is a share of solid black in
// the middle of a place, lines and rings are shares of their length, and distances are in
// box widths.

// The ink of a clean place. Fewer than 6 in 10 places of one option may be marked.
constexpr double kCleanRank = 0.4;
constexpr double kMostRowHaze = 0.04;
constexpr double kClearInk = 0.06;
constexpr double kFaintInk = 0.015;
constexpr double kNoInk = 0.011;
// Nobody fills a place and all of its edge. The tip of a shadow does.
constexpr double kLargestMark = 0.75;
constexpr double kFullRing = 0.95;
constexpr double kPartialRing = 0.88;
// A ring that partly lies on the rules of a table.
constexpr double kHalfHiddenRing = 0.7;
constexpr double kStrike = 0.72;
constexpr double kPossibleStrike = 0.45;
constexpr double kNoStrike = 0.3;
constexpr double kShadowEdge = 0.28;
// Ink this far from the middle comes from the mark on a place next to it.
constexpr double kBeside = 0.33;
// Less ink than this on a place and its edge can be the end of a mark beside it.
constexpr double kLeastNear = 0.085;
constexpr double kLeastNearIfFaint = 0.06;

// One place of a row, with the ink that clean paper seems to have taken away.
struct Spot {
  const PenView* view;
  double ink;
  // The same with the strokes that belong to other rows.
  double allInk;
};

using Row = std::vector<Spot>;

// How this student marks this sheet.
struct Habit {
  double usualInk = 0;
  bool hasMarks = false;
  bool hasFaintMarks = false;
  bool drawsRings = false;
  bool isNoisy = false;
  // Then a row without ink can hold a mark that the photo does not show.
  bool mayMissMarks = false;
};

std::vector<Row> takeAwayPaper(const PenTable& table) {
  std::vector<double> clean;
  for (std::size_t option = 0; option < table.looks.size(); ++option) {
    std::vector<double> inks;
    for (const std::vector<PenView>& row : table.rows) {
      if (row.size() > option) inks.push_back(row[option].all.middle);
    }
    const auto rank = static_cast<std::ptrdiff_t>(static_cast<double>(inks.size() - 1) * kCleanRank);
    std::nth_element(inks.begin(), inks.begin() + rank, inks.end());
    clean.push_back(inks[static_cast<std::size_t>(rank)]);
  }
  std::vector<Row> rows;
  for (const std::vector<PenView>& views : table.rows) {
    // A gray patch on a photocopy darkens all options of a row alike.
    double haze = 0;
    if (views.size() >= 4) {
      std::vector<double> inks;
      for (std::size_t i = 0; i < views.size(); ++i) inks.push_back(views[i].own.middle - clean[i]);
      const auto middle = inks.begin() + static_cast<std::ptrdiff_t>((inks.size() - 1) / 2);
      std::nth_element(inks.begin(), middle, inks.end());
      haze = std::clamp(*middle, 0.0, kMostRowHaze);
    }
    Row& row = rows.emplace_back();
    for (std::size_t i = 0; i < views.size(); ++i) {
      row.push_back({&views[i], std::max(0.0, views[i].own.middle - clean[i] - haze),
                     std::max(0.0, views[i].all.middle - clean[i] - haze)});
    }
  }
  return rows;
}

Habit findHabit(const std::vector<Row>& rows, double noise) {
  std::vector<double> clear;
  int rings = 0;
  int faint = 0;
  for (const Row& row : rows) {
    const Spot& most = *std::max_element(row.begin(), row.end(), [](const Spot& a, const Spot& b) { return a.ink < b.ink; });
    if (most.ink >= kClearInk) {
      clear.push_back(most.ink);
    } else if (std::any_of(row.begin(), row.end(), [](const Spot& spot) { return spot.view->own.ring >= kFullRing; })) {
      ++rings;
    } else if (most.ink >= kFaintInk && most.view->own.near >= 0.04 && most.view->own.line >= 0.3) {
      ++faint;
    }
  }
  const int sure = static_cast<int>(clear.size()) + rings;
  const int marked = sure + faint;
  const double all = static_cast<double>(rows.size());
  return {
      .usualInk = median(clear),
      .hasMarks = sure > 0,
      // One faint mark among clear ones is a weak pen stroke. On its own it is a warning.
      .hasFaintMarks = sure > 0 ? faint >= 2 && faint > 0.08 * marked : faint > 0.05 * all,
      .drawsRings = rings > 0.3 * std::max(1, marked),
      .isNoisy = noise > 0.05,
      .mayMissMarks = sure > 0 ? faint > 0.03 * marked || all - marked >= 0.3 * all : faint > 0.05 * all,
  };
}

enum class Look { kClean, kMarked, kDoubtful };

// Ink around the middle of the place, and not the end of a mark on another one.
bool isCentered(const Row& row, std::size_t i, const Habit& habit) {
  const Spot& spot = row[i];
  const Drawing& own = spot.view->own;
  if (spot.view->isCentered) return own.offset < 0.35;
  if (spot.view->isOutdone) return false;
  // Rings on places above and below cross in the middle of this one.
  if (habit.drawsRings) return false;
  bool othersClean = true;
  for (std::size_t k = 0; k < row.size(); ++k) {
    if (k == i) continue;
    othersClean = othersClean && row[k].view->own.near < 0.06;
  }
  if (own.offset < 0.2 && othersClean && own.line >= 0.7 && spot.ink >= 0.5 * habit.usualInk) return true;
  // A stroke of its own that lies elsewhere is not a mark on this place.
  if (!spot.view->isJoined) return false;
  return own.offset < 0.2 && spot.ink >= 0.6 * habit.usualInk;
}

Look lookAtMark(const Row& row, std::size_t i, const Habit& habit) {
  const Spot& spot = row[i];
  const Drawing& own = spot.view->own;
  const bool isRing = own.ring >= kFullRing && spot.ink < 0.05;
  // Without any clear mark on the sheet, a weak one is not to be trusted.
  const double leastInk = habit.usualInk > 0 ? 0.15 * habit.usualInk : kClearInk;
  const bool hasInk = spot.ink >= 0.1 || spot.ink >= leastInk ||
                      (habit.usualInk > 0 && spot.view->isCentered && own.near >= 0.12);
  // Noise, or print that lies a little off, can add up to some ink, but not to a line or to
  // the ink of a usual mark.
  const bool hasShape = own.line >= 0.6 || (habit.usualInk > 0 && spot.ink >= (habit.isNoisy ? 0.8 : 0.5) * habit.usualInk);
  const bool isTooLarge = own.near >= kLargestMark && spot.view->strike < kPossibleStrike;
  const bool isDrawn = own.near >= 0.08 && (spot.ink >= 0.02 || own.near >= 0.15) && hasInk && hasShape && !isTooLarge;
  const bool isMark = isRing || (isDrawn && isCentered(row, i, habit));
  // The edge of a shadow is a dark line too, but never as dark as a pen.
  const bool isOnShadowEdge = spot.view->shade >= kShadowEdge && spot.ink < std::max(0.27, 0.6 * habit.usualInk);
  if (isOnShadowEdge) return isMark || spot.ink >= 0.02 || own.near >= 0.08 ? Look::kDoubtful : Look::kClean;
  // A stroke that no place explains may be the real mark, drawn beside its place.
  if (isMark && spot.view->hasStray && !spot.view->isCentered) return Look::kDoubtful;
  return isMark ? Look::kMarked : Look::kClean;
}

// The marks that were found in a row so far.
struct Found {
  std::vector<std::size_t> marked;
  std::vector<std::size_t> doubtful;
  double ink = 0;
  double near = 0;
  // True if a mark is a ring, which leaves no ink in the middle.
  bool hasRing = false;
};

bool isBesideStruckMark(const Row& row, std::size_t i, const Found& found) {
  return !row[i].view->isCentered && row[i].ink <= 0.35 * found.ink && row[i].view->own.ring < kPartialRing &&
         std::any_of(found.marked.begin(), found.marked.end(), [&](std::size_t mark) {
           return (mark + 1 == i || i + 1 == mark) && row[mark].view->strike >= kStrike;
         });
}

// Tells whether a place without a clear mark still has something that could be one.
bool mayBeMarked(const Row& row, std::size_t i, const Habit& habit, const Found& found) {
  const Spot& spot = row[i];
  const Drawing& own = spot.view->own;
  if (own.ring >= kPartialRing || spot.view->hasStray) return true;
  if (spot.view->isCentered) return true;
  const bool hasMark = !found.marked.empty();
  const double leastNear = habit.mayMissMarks ? kLeastNearIfFaint : kLeastNear;
  // The arms of large marks on other rows reach into this place, but not into its middle.
  if (found.ink >= 0.25 && spot.view->isJoined && spot.ink < 0.05 * found.ink && own.offset >= 0.2 && own.near < 0.16) {
    return false;
  }
  if (hasMark && !spot.view->isCentered && own.offset >= kBeside) {
    const double mostNear = std::min(0.3 * found.near, leastNear);
    const bool isSmall = spot.ink <= 0.3 * found.ink && own.near <= mostNear && own.line < 0.6;
    if (found.hasRing && found.ink < 0.05 ? spot.ink <= 0.07 : isSmall) return false;
  }
  if (spot.ink >= 0.1 && spot.ink >= 0.12 * found.ink) return true;
  if (habit.hasFaintMarks && spot.ink >= 0.012 && own.line >= 0.2) return true;
  if (spot.ink >= std::max(0.02, 0.1 * found.ink) && own.line >= 0.35) return true;
  if (spot.allInk - spot.ink >= 0.02 && spot.allInk >= std::max(0.03, 0.15 * found.ink)) return true;
  return own.near >= (hasMark ? leastNear : own.offset < 0.5 ? 0.06 : 0.12);
}

// A blank row on a sheet with faint marks can hold a mark that the photo lost.
bool isSurelyBlank(const Row& row, const Habit& habit) {
  double near = 0;
  for (const Spot& spot : row) near += spot.view->own.near;
  if (near >= 0.05) return false;
  return std::all_of(row.begin(), row.end(), [&](const Spot& spot) {
           return spot.allInk < 0.025 && !spot.view->isCentered && !spot.view->isInShortBlock &&
                  spot.view->own.ring < kHalfHiddenRing &&
                  (!habit.hasMarks || spot.ink < kNoInk);
         }) &&
         !habit.mayMissMarks;
}

Choice readRow(const Row& row, const Habit& habit) {
  Found found;
  std::vector<bool> isDoubtful(row.size());
  for (std::size_t i = 0; i < row.size(); ++i) {
    const Look look = lookAtMark(row, i, habit);
    isDoubtful[i] = look == Look::kDoubtful;
    if (look != Look::kMarked) continue;
    found.marked.push_back(i);
    found.ink = std::max(found.ink, row[i].ink);
    found.near = std::max(found.near, row[i].view->own.near);
    found.hasRing = found.hasRing || row[i].view->own.ring >= kFullRing;
  }
  for (std::size_t i = 0; i < row.size(); ++i) {
    if (std::find(found.marked.begin(), found.marked.end(), i) != found.marked.end()) continue;
    const bool isEdge = isDoubtful[i] && !row[i].view->hasStray && row[i].ink < 0.2 * found.ink;
    if (isEdge) continue;
    if (isDoubtful[i] || (!isBesideStruckMark(row, i, found) && mayBeMarked(row, i, habit, found))) {
      found.doubtful.push_back(i);
    }
  }

  const std::vector<std::size_t>& marked = found.marked;
  const auto strike = [&](std::size_t i) { return row[i].view->strike; };
  if (found.doubtful.empty()) {
    if (marked.empty() && isSurelyBlank(row, habit)) return Blank{};
    if (marked.size() == 1 && strike(marked[0]) < kPossibleStrike) return Chosen{marked[0]};
    if (marked.size() == 2) {
      const std::size_t struck = strike(marked[0]) > strike(marked[1]) ? marked[0] : marked[1];
      const std::size_t other = struck == marked[0] ? marked[1] : marked[0];
      if (strike(struck) >= kStrike && strike(other) < kNoStrike) return Chosen{other};
    }
  }
  if (marked.size() >= 2) return SeveralMarked{marked};
  std::vector<std::size_t> options = marked;
  options.insert(options.end(), found.doubtful.begin(), found.doubtful.end());
  std::sort(options.begin(), options.end());
  return Unclear{options};
}

// An option that is marked in most rows looks as if the marks were print. Then no row is sure.
std::optional<std::size_t> findHiddenMarks(const PenTable& table) {
  std::vector<double> middles;
  for (const PrintLook& look : table.looks) middles.push_back(look.middle);
  const double usual = median(middles);
  for (std::size_t i = 0; i < middles.size(); ++i) {
    if (middles[i] > 1.8 * usual + 0.1) return i;
  }
  return std::nullopt;
}

}

ReadChoices readChoices(const PenTable& table) {
  if (const auto hidden = findHiddenMarks(table)) {
    return {std::vector<Choice>(table.rows.size(), Unclear{{*hidden}}), true};
  }
  const std::vector<Row> rows = takeAwayPaper(table);
  const Habit habit = findHabit(rows, table.noise);
  ReadChoices result{{}, habit.mayMissMarks};
  for (const Row& row : rows) result.choices.push_back(readRow(row, habit));
  return result;
}

}
