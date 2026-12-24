#include "score.hpp"

#include "draw_layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace butir::tools {

namespace {

using scanner::Box;
using scanner::Layout;
using scanner::Point;
using scanner::Question;

// The largest allowed distance between option centres, as a part of the true box's side.
constexpr double kMaxCentreOffset = 0.25;

double distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

Point centreOf(const Box& box) {
  Point sum{0, 0};
  for (const Point corner : box.corners) sum = {sum.x + corner.x / 4, sum.y + corner.y / 4};
  return sum;
}

double sideOf(const Box& box) {
  double sum = 0;
  for (std::size_t i = 0; i < 4; ++i) sum += distance(box.corners[i], box.corners[(i + 1) % 4]);
  return sum / 4;
}

double offsetInBoxes(const Box& truth, const Box& found) {
  return distance(centreOf(truth), centreOf(found)) / sideOf(truth);
}

bool isSameWayUp(const Box& truth, const Box& found) {
  const auto nearest = std::ranges::min_element(
      truth.corners, {}, [&](Point corner) { return distance(corner, found.corners[0]); });
  return nearest == truth.corners.begin();
}

bool isInside(const Box& box, const LayoutFile& photo) {
  return std::ranges::all_of(box.corners, [&](Point corner) {
    return corner.x >= 0 && corner.y >= 0 && corner.x <= photo.imageWidth && corner.y <= photo.imageHeight;
  });
}

std::vector<const Question*> byNumber(const Layout& layout) {
  std::vector<const Question*> questions;
  for (const Question& question : layout.questions) questions.push_back(&question);
  std::ranges::stable_sort(questions, {}, [](const Question* question) { return question->number; });
  return questions;
}

// The first thing that is wrong with the answers, or nothing.
std::string findMistake(const Layout& truth, const Layout& found) {
  if (truth.questions.size() != found.questions.size()) {
    return "found " + std::to_string(found.questions.size()) + " of " + std::to_string(truth.questions.size()) +
           " questions";
  }
  const auto expected = byNumber(truth);
  const auto actual = byNumber(found);
  for (std::size_t i = 0; i < expected.size(); ++i) {
    if (expected[i]->number != actual[i]->number) {
      return "question " + std::to_string(expected[i]->number) + " is missing, and there is a question " +
             std::to_string(actual[i]->number) + " instead";
    }
  }
  for (std::size_t i = 0; i < expected.size(); ++i) {
    if (expected[i]->options.size() != actual[i]->options.size()) {
      return "question " + std::to_string(expected[i]->number) + " has " +
             std::to_string(actual[i]->options.size()) + " options instead of " +
             std::to_string(expected[i]->options.size());
    }
  }

  double worst = 0;
  std::string worstOption;
  for (std::size_t i = 0; i < expected.size(); ++i) {
    for (std::size_t option = 0; option < expected[i]->options.size(); ++option) {
      const double offset = offsetInBoxes(expected[i]->options[option], actual[i]->options[option]);
      const auto name = [&] {
        return "question " + std::to_string(expected[i]->number) + " option " + static_cast<char>('A' + option);
      };
      if (std::isnan(offset)) return name() + " has no position";
      if (offset <= worst) continue;
      worst = offset;
      worstOption = name();
    }
  }
  if (worst > kMaxCentreOffset) {
    char offset[32];
    std::snprintf(offset, sizeof offset, "%.2f", worst);
    return worstOption + " is " + offset + " boxes off";
  }
  for (std::size_t i = 0; i < expected.size(); ++i) {
    for (std::size_t option = 0; option < expected[i]->options.size(); ++option) {
      if (!isSameWayUp(expected[i]->options[option], actual[i]->options[option])) {
        return "question " + std::to_string(expected[i]->number) + " has the wrong way up";
      }
    }
  }
  return "";
}

bool isSameField(const Box& truth, const Box& found) {
  const double tolerance = std::max(12.0, 0.06 * distance(truth.corners[3], truth.corners[2]));
  return distance(truth.corners[2], found.corners[2]) <= tolerance &&
         distance(truth.corners[3], found.corners[3]) <= tolerance;
}

bool isSameGrid(const scanner::NumberGrid& truth, const scanner::NumberGrid& found) {
  return std::ranges::equal(truth.columns, found.columns, [](const auto& expected, const auto& actual) {
    return std::ranges::equal(expected, actual, [](const Box& a, const Box& b) {
      return offsetInBoxes(a, b) <= kMaxCentreOffset;
    });
  });
}

// Pairs each true item with one found item. Returns how many pairs there are.
template <typename Item, typename IsSame>
int countPairs(const std::vector<Item>& truth, const std::vector<Item>& found, IsSame isSame) {
  std::vector<bool> used(found.size());
  int pairs = 0;
  for (const Item& expected : truth) {
    for (std::size_t i = 0; i < found.size(); ++i) {
      if (used[i] || !isSame(expected, found[i])) continue;
      used[i] = true;
      ++pairs;
      break;
    }
  }
  return pairs;
}

IdentityScore scoreIdentity(const Layout& truth, const Layout& found) {
  const int fields = countPairs(truth.writingFields, found.writingFields,
                                [](const auto& a, const auto& b) { return isSameField(a.area, b.area); });
  const int grids = countPairs(truth.numberGrids, found.numberGrids, isSameGrid);
  return {
      .fieldsFound = fields,
      .fieldsMissed = static_cast<int>(truth.writingFields.size()) - fields,
      .fieldsExtra = static_cast<int>(found.writingFields.size()) - fields,
      .gridsFound = grids,
      .gridsMissed = static_cast<int>(truth.numberGrids.size()) - grids,
      .gridsExtra = static_cast<int>(found.numberGrids.size()) - grids,
  };
}

PageKind kindOf(const LayoutFile& truth) {
  if (!truth.layout) return PageKind::kOtherPage;
  const bool isWhole = std::ranges::all_of(truth.layout->questions, [&](const Question& question) {
    return std::ranges::all_of(question.options, [&](const Box& option) { return isInside(option, truth); });
  });
  return isWhole ? PageKind::kReadableSheet : PageKind::kCutOffSheet;
}

}

std::string_view describe(Outcome outcome) {
  switch (outcome) {
    case Outcome::kRight: return "right";
    case Outcome::kRightButUnsure: return "right but unsure";
    case Outcome::kWrongButFlagged: return "wrong and flagged unsure";
    case Outcome::kNotFound: return "not found";
    case Outcome::kWrongWithoutFlag: return "WRONG WITHOUT A FLAG";
  }
  return "";
}

SheetScore scoreSheet(const LayoutFile& truth, const scanner::LayoutDetection& detection) {
  const PageKind page = kindOf(truth);
  const Layout found = layoutOf(detection);
  const bool isFound = std::holds_alternative<scanner::LayoutFound>(detection);
  const bool isNotFound = std::holds_alternative<scanner::LayoutNotFound>(detection);

  if (page == PageKind::kReadableSheet) {
    const IdentityScore identity = scoreIdentity(*truth.layout, found);
    if (isNotFound) return {page, Outcome::kNotFound, std::string{scanner::describe(std::get<scanner::LayoutNotFound>(detection).reason)}, identity};
    std::string mistake = findMistake(*truth.layout, found);
    if (mistake.empty()) return {page, isFound ? Outcome::kRight : Outcome::kRightButUnsure, "", identity};
    return {page, isFound ? Outcome::kWrongWithoutFlag : Outcome::kWrongButFlagged, std::move(mistake), identity};
  }

  if (isNotFound) return {page, Outcome::kRight, "", {}};
  const std::string count = std::to_string(found.questions.size()) + " questions";
  if (page == PageKind::kCutOffSheet) {
    if (!isFound) return {page, Outcome::kRight, "", {}};
    return {page, Outcome::kWrongWithoutFlag, "some answers are outside the photo, but it is sure of " + count, {}};
  }
  return {page, isFound ? Outcome::kWrongWithoutFlag : Outcome::kWrongButFlagged,
          "not an answer sheet, but it found " + count, {}};
}

}
