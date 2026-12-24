#include "form.hpp"

#include "geometry.hpp"
#include "sections.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace butir::scanner {

namespace {

// How alike two places with the same print are, and a place with print that a pen has crossed.
constexpr double kSamePrint = 0.6;
constexpr double kSomePrint = 0.45;
constexpr double kMarkedInk = 0.15;
constexpr std::ptrdiff_t kFewestClean = 4;
// How alike a place without an option and an option may be. The place is less exact.
constexpr double kStrayPrint = 0.5;
constexpr double kHintOfPrint = 0.25;
constexpr double kLikelyPrint = 0.4;
constexpr double kFewHints = 0.25;
constexpr std::array kNudges{Point{-1, 0},  Point{1, 0},  Point{0, -1}, Point{0, 1},
                             Point{-1, -1}, Point{1, -1}, Point{-1, 1}, Point{1, 1}};
// More options than this where the form has none, as a share of the places.
constexpr double kMostStrayOptions = 0.45;
// The next best way to line up the sheets must score below this share of the best one.
constexpr double kClearlyBetter = 0.98;
constexpr double kSureLetters = 0.05;
constexpr double kMoreText = 1.3;

double correlate(const PrintShape& a, const PrintShape& b, bool turned) {
  double sumA = 0;
  double sumB = 0;
  double sumAA = 0;
  double sumBB = 0;
  double sumAB = 0;
  const std::size_t count = a.darkness.size();
  for (std::size_t i = 0; i < count; ++i) {
    const double x = a.darkness[turned ? count - 1 - i : i];
    const double y = b.darkness[i];
    sumA += x;
    sumB += y;
    sumAA += x * x;
    sumBB += y * y;
    sumAB += x * y;
  }
  const double n = static_cast<double>(count);
  const double spread = (sumAA - sumA * sumA / n) * (sumBB - sumB * sumB / n);
  return spread <= 0 ? 0 : (sumAB - sumA * sumB / n) / std::sqrt(spread);
}

// How much better the letters fit as the saved sheet has them than with the page upside down.
double upsideUp(const PenTable& table, const std::vector<PrintShape>& saved) {
  double better = 0;
  for (std::size_t i = 0; i < saved.size(); ++i) {
    const PrintShape here = shrinkPrint(table.looks[i]);
    better += correlate(here, saved[i], false) - correlate(here, saved[saved.size() - 1 - i], true);
  }
  return better / static_cast<double>(saved.size());
}

bool isOutside(const Box& box, const GrayImageView& photo) {
  return std::any_of(box.corners.begin(), box.corners.end(), [&](Point corner) {
    return !(corner.x >= 0 && corner.y >= 0 && corner.x <= photo.width && corner.y <= photo.height);
  });
}

}

std::vector<std::vector<Box>> placesBeside(const std::vector<Question>& questions) {
  const auto move = [](Box box, double x, double y) {
    for (Point& corner : box.corners) corner = {corner.x + x, corner.y + y};
    return box;
  };
  std::vector<std::vector<Box>> places;
  const std::vector<Section> sections = findSections(questions);
  for (const Section& section : sections) {
    std::vector<Box>& right = places.emplace_back();
    for (const std::size_t i : section.questions) {
      right.push_back(move(questions[i].options.back(), section.optionStep, 0));
    }
    // The next row can follow a wider gap. The other blocks may show how wide, or else this
    // looks at every distance.
    const double width = widthOf(questions[section.questions.front()].options.front());
    const double nearest = section.rowStep > 0 ? section.rowStep : 1.1 * width;
    std::vector<double> steps;
    for (const Section& other : sections) {
      const double step = other.widestRowStep;
      const bool known = std::any_of(steps.begin(), steps.end(), [&](double s) { return std::abs(s - step) < 0.03 * width; });
      if (step > 0 && !known) steps.push_back(step);
    }
    for (double step = nearest; step < 2.1 * nearest; step += 0.12 * width) steps.push_back(step);
    for (const double step : steps) {
      std::vector<Box>& below = places.emplace_back();
      for (const Box& box : questions[section.questions.back()].options) below.push_back(move(box, 0, step));
    }
  }
  // The first question of one more block, if the blocks stand side by side.
  if (sections.size() >= 2) {
    const auto topLeft = [&](const Section& section) { return centerOf(questions[section.questions.front()].options.front()); };
    const auto rightmost =
        std::max_element(sections.begin(), sections.end(),
                         [&](const Section& a, const Section& b) { return topLeft(a).x < topLeft(b).x; });
    double step = 0;
    for (const Section& other : sections) {
      const double gap = topLeft(*rightmost).x - topLeft(other).x;
      if (gap > 0 && (step == 0 || gap < step)) step = gap;
    }
    // Blocks are not all exactly as wide.
    const std::vector<Box>& options = questions[rightmost->questions.front()].options;
    const double width = widthOf(options.front());
    for (double more = -0.36; more < 0.4; more += 0.12) {
      std::vector<Box>& next = places.emplace_back();
      for (const Box& box : options) next.push_back(move(box, step + more * width, 0));
    }
  }
  // Some questions can have fewer options than the others, right below them.
  std::erase_if(places, [&](const std::vector<Box>& list) {
    return std::any_of(list.begin(), list.end(), [&](const Box& place) {
      const Point center = centerOf(place);
      return std::any_of(questions.begin(), questions.end(), [&](const Question& question) {
        return std::any_of(question.options.begin(), question.options.end(), [&](const Box& option) {
          const Point other = centerOf(option);
          return std::hypot(center.x - other.x, center.y - other.y) < 0.95 * widthOf(option);
        });
      });
    });
  });
  return places;
}

bool holdsOptions(const InkImage& ink, const std::vector<Box>& places, const std::vector<PrintLook>& looks) {
  // The place is worked out from the ones beside it, so it can be a little off.
  const auto isLike = [&](const Box& place, const PrintLook& look) {
    const double here = comparePrint(ink, place, look);
    if (here > kStrayPrint || here < kHintOfPrint) return here > kStrayPrint;
    const double step = 0.08 * widthOf(place);
    return std::any_of(kNudges.begin(), kNudges.end(), [&](Point nudge) {
      Box moved = place;
      for (Point& corner : moved.corners) corner = {corner.x + nudge.x * step, corner.y + nudge.y * step};
      return comparePrint(ink, moved, look) > kStrayPrint;
    });
  };
  const auto count = std::count_if(places.begin(), places.end(), [&](const Box& place) {
    return std::any_of(looks.begin(), looks.end(), [&](const PrintLook& look) { return isLike(place, look); });
  });
  return static_cast<double>(count) > kMostStrayOptions * static_cast<double>(places.size());
}

bool areEmpty(const InkImage& ink, const std::vector<Box>& places, const std::vector<PrintLook>& looks) {
  const auto count = std::count_if(places.begin(), places.end(), [&](const Box& place) {
    return std::any_of(looks.begin(), looks.end(),
                       [&](const PrintLook& look) { return comparePrint(ink, place, look) > kLikelyPrint; });
  });
  return static_cast<double>(count) < kFewHints * static_cast<double>(places.size());
}

bool hasBlockBeside(const InkImage& ink, const std::vector<PrintedMark>& page, const Homography& pageToInk,
                   const SavedLayout& saved, const SheetMap& map, const std::vector<PrintLook>& looks) {
  const std::vector<Question>& questions = saved.layout.questions;
  const double width = widthOf(map.apply(questions.front().options.front()));
  std::vector<Point> known;
  for (const PrintedMark& mark : saved.marks) known.push_back(map.applyRough(mark.center));
  double rightmost = 0;
  for (const Question& question : questions) {
    rightmost = std::max(rightmost, map.applyRough(centerOf(question.options.back())).x);
  }

  // Unknown marks, with the options that each one looks like.
  struct Candidate {
    Point center;
    std::vector<bool> isLike;
  };
  std::vector<Candidate> candidates;
  for (const PrintedMark& mark : page) {
    const double size = std::max(mark.width, mark.height);
    const Point at = mark.center;
    if (at.x < rightmost + width || size < 0.35 * width || size > 1.3 * width) continue;
    const bool isKnown = std::any_of(known.begin(), known.end(),
                                     [&](Point p) { return std::hypot(p.x - at.x, p.y - at.y) < width / 2; });
    if (isKnown) continue;
    const double half = width / 2;
    Box place{{Point{at.x - half, at.y - half}, Point{at.x + half, at.y - half},
               Point{at.x + half, at.y + half}, Point{at.x - half, at.y + half}}};
    for (Point& corner : place.corners) corner = pageToInk.apply(corner);
    Candidate candidate{at, {}};
    for (const PrintLook& look : looks) candidate.isLike.push_back(comparePrint(ink, place, look) > kSamePrint);
    const auto like = std::find(candidate.isLike.begin(), candidate.isLike.end(), true);
    if (like != candidate.isLike.end()) candidates.push_back(std::move(candidate));
  }

  for (const Section& section : findSections(questions)) {
    const std::vector<Box>& options = questions[section.questions.front()].options;
    if (options.size() < 2) continue;
    const Point first = map.applyRough(centerOf(options[0]));
    const Point second = map.applyRough(centerOf(options[1]));
    const double step = std::hypot(second.x - first.x, second.y - first.y);
    // Pen marks can hide some of the options.
    const std::size_t fewest = options.size() >= 4 ? 3 : 2;
    for (const Candidate& start : candidates) {
      for (std::size_t option = 0; option + fewest <= options.size(); ++option) {
        std::size_t length = start.isLike[option] ? 1 : 0;
        Point at = start.center;
        while (length > 0 && length < fewest) {
          const auto next = std::find_if(candidates.begin(), candidates.end(), [&](const Candidate& other) {
            return other.isLike[option + length] && std::abs(other.center.x - at.x - step) < 0.1 * step &&
                   std::abs(other.center.y - at.y) < 0.15 * width;
          });
          if (next == candidates.end()) break;
          at = next->center;
          ++length;
        }
        if (length == fewest) return true;
      }
    }
  }
  return false;
}

bool isSurelyAligned(const Alignment& alignment, const PenTable& table, const std::vector<PrintShape>& saved) {
  if (table.looks.size() != saved.size()) return false;
  const double upside = upsideUp(table, saved);
  if (alignment.rivalScore() > kClearlyBetter * alignment.score() || upside < -kSureLetters) return false;
  // Letters show which side is up. Empty bubbles do not, so then the text around them must.
  return upside > kSureLetters || alignment.textFound > kMoreText * alignment.rivalTextFound;
}

bool isCutOff(const Layout& layout, const GrayImageView& photo) {
  const auto outside = [&](const Box& box) { return isOutside(box, photo); };
  return std::any_of(layout.writingFields.begin(), layout.writingFields.end(),
                     [&](const WritingField& field) { return outside(field.area); }) ||
         std::any_of(layout.questions.begin(), layout.questions.end(), [&](const Question& question) {
           return std::any_of(question.options.begin(), question.options.end(), outside);
         }) ||
         std::any_of(layout.numberGrids.begin(), layout.numberGrids.end(), [&](const NumberGrid& grid) {
           return std::any_of(grid.columns.begin(), grid.columns.end(), [&](const std::array<Box, 10>& column) {
             return std::any_of(column.begin(), column.end(), outside);
           });
         });
}

bool showsOptions(const PenTable& table) {
  const bool hasEmptyRow = std::any_of(table.rows.begin(), table.rows.end(), [](const std::vector<PenView>& row) {
    return std::all_of(row.begin(), row.end(), [](const PenView& view) { return view.print < kSomePrint; });
  });
  if (hasEmptyRow) return false;
  for (std::size_t option = 0; option < table.looks.size(); ++option) {
    std::vector<double> all;
    std::vector<double> clean;
    for (const std::vector<PenView>& row : table.rows) {
      if (row.size() <= option) continue;
      all.push_back(row[option].print);
      if (row[option].all.middle < kMarkedInk) clean.push_back(row[option].print);
    }
    // With two options, half of the places can be marked. They look alike only below the marks.
    if (median(std::ssize(clean) >= kFewestClean ? clean : all) < kSamePrint) return false;
  }
  return true;
}

bool showsDigits(const PenTable& table) {
  return std::all_of(table.rows.begin(), table.rows.end(), [](const std::vector<PenView>& row) {
    const auto alike = std::count_if(row.begin(), row.end(), [](const PenView& view) { return view.print >= kSomePrint; });
    return 2 * alike >= std::ssize(row);
  });
}

}
