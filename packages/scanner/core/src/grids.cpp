#include "grids.hpp"

#include "columns.hpp"
#include "glyphs.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace butir::scanner {

namespace {

constexpr int kDigits = 10;
constexpr std::size_t kFewestColumns = 2;
// Marks that must be seen in a column. Pen strokes can join a few of them.
constexpr int kFewestMarks = 7;
// How well the digits of a column must match on average, over the marks that were seen.
constexpr double kReadableDigits = 0.5;
// Pen marks hide some digits, so only this many must beat every other digit.
constexpr int kFewestCertainDigits = 5;
constexpr double kWidestStep = 3;
constexpr double kUnevenColumn = 0.2;

struct DigitColumn {
  double x;
  double top;
  double step;
  double width;
  double height;
  double match;
};

struct ReadMark {
  double y;
  std::array<double, kDigits> matches;
};

double medianStep(const std::vector<ReadMark>& marks) {
  std::vector<double> steps;
  for (std::size_t i = 1; i < marks.size(); ++i) steps.push_back(marks[i].y - marks[i - 1].y);
  return median(steps);
}

// Finds where 0 to 9 fits best in a stack of marks.
std::optional<DigitColumn> readDigits(const Page& page, const Column& column) {
  if (std::ssize(column.marks) < kFewestMarks) return std::nullopt;
  std::vector<ReadMark> marks;
  for (const Mark& mark : page.marks) {
    if (std::abs(mark.box.centerX() - column.x) > column.size() * kAlignment) continue;
    if (!similar(mark.size(), column.size())) continue;
    ReadMark read{mark.box.centerY(), {}};
    const GlyphPatch shape = readMark(page, mark);
    for (int digit = 0; digit < kDigits; ++digit) {
      read.matches[static_cast<std::size_t>(digit)] = matchGlyph(shape, static_cast<char>('0' + digit));
    }
    marks.push_back(read);
  }
  if (std::ssize(marks) < kFewestMarks) return std::nullopt;
  std::sort(marks.begin(), marks.end(), [](const ReadMark& a, const ReadMark& b) { return a.y < b.y; });
  const double step = medianStep(marks);
  if (step < column.size() * 0.8 || step > column.size() * kWidestStep) return std::nullopt;

  DigitColumn best{column.x, 0, step, column.width, column.height, 0};
  for (const ReadMark& first : marks) {
    double sum = 0;
    int seen = 0;
    int certain = 0;
    double lastY = first.y;
    double lastDigit = 0;
    for (const ReadMark& mark : marks) {
      if (mark.y < first.y) continue;
      const double place = lastDigit + (mark.y - lastY) / step;
      const int digit = static_cast<int>(std::lround(place));
      if (digit >= kDigits) break;
      if (std::abs(place - digit) > kAlignment) continue;
      const double match = mark.matches[static_cast<std::size_t>(digit)];
      sum += match;
      ++seen;
      if (match >= *std::max_element(mark.matches.begin(), mark.matches.end())) ++certain;
      lastY = mark.y;
      lastDigit = digit;
    }
    if (seen < kFewestMarks || certain < kFewestCertainDigits || sum / seen < kReadableDigits) continue;
    if (sum / seen <= best.match) continue;
    best.match = sum / seen;
    best.top = first.y;
    best.step = lastDigit > 0 ? (lastY - first.y) / lastDigit : step;
  }
  if (best.match == 0) return std::nullopt;
  return best;
}

bool sameGrid(const DigitColumn& a, const DigitColumn& b) {
  const double size = std::max(a.width, a.height);
  return std::abs(a.top - b.top) < size * 2 * kAlignment && b.x - a.x < size * kWidestStep * 2;
}

double medianGap(const std::vector<double>& xs) {
  std::vector<double> gaps;
  for (std::size_t i = 1; i < xs.size(); ++i) gaps.push_back(xs[i] - xs[i - 1]);
  return median(gaps);
}

// Columns whose digits did not read well still stand between or beside those that did.
std::vector<double> completeColumns(const Page& page, const std::vector<DigitColumn>& found) {
  const DigitColumn& model = found.front();
  const double size = std::max(model.width, model.height);
  const auto isColumn = [&](double x) {
    int seen = 0;
    for (int digit = 0; digit < kDigits; ++digit) {
      const double y = model.top + digit * model.step;
      if (std::any_of(page.marks.begin(), page.marks.end(), [&](const Mark& mark) {
            return std::abs(mark.box.centerX() - x) < size * kAlignment &&
                   std::abs(mark.box.centerY() - y) < size * kAlignment && similar(mark.size(), size);
          })) {
        ++seen;
      }
    }
    return seen >= kFewestMarks;
  };
  double closest = found[1].x - found[0].x;
  for (std::size_t i = 2; i < found.size(); ++i) closest = std::min(closest, found[i].x - found[i - 1].x);
  std::vector<double> xs{found.front().x};
  for (std::size_t i = 1; i < found.size(); ++i) {
    const double gap = found[i].x - found[i - 1].x;
    const int steps = std::max(1, static_cast<int>(std::lround(gap / closest)));
    for (int k = 1; k < steps; ++k) {
      const double x = found[i - 1].x + gap * k / steps;
      if (isColumn(x)) xs.push_back(x);
    }
    xs.push_back(found[i].x);
  }
  const double step = medianGap(xs);
  while (isColumn(xs.front() - step)) xs.insert(xs.begin(), xs.front() - step);
  while (isColumn(xs.back() + step)) xs.push_back(xs.back() + step);
  return xs;
}

bool areEven(const std::vector<double>& xs) {
  const double usual = medianGap(xs);
  for (std::size_t i = 1; i < xs.size(); ++i) {
    if (std::abs(xs[i] - xs[i - 1] - usual) > kUnevenColumn * usual) return false;
  }
  return true;
}

Rect snapToMark(const Page& page, const DigitColumn& model, double x, double y) {
  const double size = std::max(model.width, model.height);
  for (const Mark& mark : page.marks) {
    if (std::abs(mark.box.centerX() - x) < size * kAlignment / 2 &&
        std::abs(mark.box.centerY() - y) < size * kAlignment &&
        std::abs(mark.box.width() - model.width) < size * 0.15 &&
        std::abs(mark.box.height() - model.height) < size * 0.15) {
      x = mark.box.centerX();
      y = mark.box.centerY();
      break;
    }
  }
  return {x - model.width / 2, y - model.height / 2, x + model.width / 2, y + model.height / 2};
}

}

Rect DigitGrid::area() const {
  Rect area = columns.front().front();
  for (const auto& column : columns) {
    for (const Rect& box : column) {
      area.left = std::min(area.left, box.left);
      area.top = std::min(area.top, box.top);
      area.right = std::max(area.right, box.right);
      area.bottom = std::max(area.bottom, box.bottom);
    }
  }
  return area;
}

std::vector<DigitGrid> findDigitGrids(const Page& page) {
  std::vector<DigitColumn> columns;
  for (const Column& column : findColumns(page)) {
    const std::optional<DigitColumn> digits = readDigits(page, column);
    if (!digits) continue;
    // A broken stack of marks can give the same column twice.
    const bool isRepeated =
        !columns.empty() && digits->x - columns.back().x < 0.8 * std::max(digits->width, digits->height);
    if (!isRepeated) columns.push_back(*digits);
  }
  std::vector<DigitGrid> grids;
  for (std::size_t start = 0; start < columns.size();) {
    std::size_t end = start + 1;
    while (end < columns.size() && sameGrid(columns[end - 1], columns[end])) ++end;
    const std::vector<DigitColumn> found(columns.begin() + static_cast<std::ptrdiff_t>(start),
                                         columns.begin() + static_cast<std::ptrdiff_t>(end));
    start = end;
    if (found.size() < kFewestColumns) continue;
    const std::vector<double> xs = completeColumns(page, found);
    DigitGrid grid{{}, areEven(xs)};
    for (const double x : xs) {
      const DigitColumn& nearest = *std::min_element(
          found.begin(), found.end(), [&](const DigitColumn& a, const DigitColumn& b) {
            return std::abs(a.x - x) < std::abs(b.x - x);
          });
      std::array<Rect, kDigits> boxes;
      for (int digit = 0; digit < kDigits; ++digit) {
        boxes[static_cast<std::size_t>(digit)] =
            snapToMark(page, nearest, x, nearest.top + digit * nearest.step);
      }
      grid.columns.push_back(boxes);
    }
    grids.push_back(std::move(grid));
  }
  return grids;
}

}
