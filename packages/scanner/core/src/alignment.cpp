#include "alignment.hpp"

#include "lattice.hpp"
#include "sections.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <numeric>
#include <optional>

namespace butir::scanner {

namespace {

// Two sheets are compared in steps of this many pixels, on a page about 2000 pixels long.
constexpr double kVoteCell = 10;
constexpr std::size_t kPeaks = 3;
constexpr std::size_t kLatticesTried = 3;
constexpr std::size_t kScalesTried = 5;
constexpr double kSameMark = 4;

struct Scale {
  double x;
  double y;
};

struct Peak {
  Point shift;
  int votes;
};

struct Start {
  Scale scale;
  Point shift;
  // How far the paper bends down, and to the right, half a sheet away from the middle.
  Point bend{0, 0};
};

constexpr double kSizeTolerance = 0.12;
constexpr double kSizeSlack = 1.5;

bool isSameSize(const PrintedMark& a, const PrintedMark& b, Scale scale) {
  const auto close = [](double p, double q) { return std::abs(p - q) < kSizeSlack + kSizeTolerance * std::max(p, q); };
  return close(a.width * scale.x, b.width) && close(a.height * scale.y, b.height);
}

// The typical steps between neighbours and the size of the marks in one lattice.
struct Pitch {
  double across;
  double down;
  double width;
  double height;
};

std::vector<Pitch> findPitches(const std::vector<PrintedMark>& printed) {
  std::vector<Mark> marks;
  for (const PrintedMark& mark : printed) {
    marks.push_back({{mark.center.x - mark.width / 2, mark.center.y - mark.height / 2,
                      mark.center.x + mark.width / 2, mark.center.y + mark.height / 2}});
  }
  std::vector<Pitch> pitches;
  for (const Lattice& lattice : findLattices(marks)) {
    std::vector<double> across;
    std::vector<double> down;
    std::vector<double> widths;
    std::vector<double> heights;
    for (const Tile& tile : lattice.tiles) {
      const Rect& from = marks[static_cast<std::size_t>(tile.topLeft)].box;
      const Rect& right = marks[static_cast<std::size_t>(tile.topRight)].box;
      const Rect& below = marks[static_cast<std::size_t>(tile.bottomLeft)].box;
      across.push_back(right.centerX() - from.centerX());
      down.push_back(below.centerY() - from.centerY());
      widths.push_back(from.width());
      heights.push_back(from.height());
    }
    pitches.push_back({median(across), median(down), median(widths), median(heights)});
    if (pitches.size() == kLatticesTried) break;
  }
  return pitches;
}

// The same from the layout, which knows it even if the first photo was poor.
std::vector<Pitch> findPitches(const SavedLayout& saved) {
  std::vector<Pitch> pitches;
  const auto add = [&](const std::vector<const Box*>& boxes, double across, double down) {
    if (across <= 0 || down <= 0) return;
    std::vector<double> widths;
    std::vector<double> heights;
    for (const PrintedMark& mark : saved.marks) {
      for (const Box* box : boxes) {
        const Point center = centerOf(*box);
        const double width = widthOf(*box);
        if (std::hypot(center.x - mark.center.x, center.y - mark.center.y) > 0.25 * width) continue;
        if (std::max(mark.width, mark.height) < 0.4 * width) continue;
        widths.push_back(mark.width);
        heights.push_back(mark.height);
      }
    }
    const double width = widths.empty() ? widthOf(*boxes.front()) : median(widths);
    const double height = heights.empty() ? width : median(heights);
    pitches.push_back({across, down, width, height});
  };
  for (const Section& section : findSections(saved.layout.questions)) {
    std::vector<const Box*> boxes;
    std::vector<double> steps;
    for (std::size_t i = 0; i < section.questions.size(); ++i) {
      const std::vector<Box>& options = saved.layout.questions[section.questions[i]].options;
      for (const Box& box : options) boxes.push_back(&box);
      if (i == 0) continue;
      const Box& above = saved.layout.questions[section.questions[i - 1]].options.front();
      steps.push_back(centerOf(options.front()).y - centerOf(above).y);
    }
    add(boxes, section.optionStep, median(steps));
  }
  return pitches;
}

bool differs(double a, double b, double share) { return std::abs(a - b) > share * std::max(a, b); }

// Sheets of one form differ in scale as their pitches do. The likeliest scales come first.
std::vector<Scale> findScales(const std::vector<Pitch>& saved, const std::vector<Pitch>& page) {
  struct Guess {
    Scale scale;
    double error;
  };
  std::vector<Guess> guesses;
  for (const Pitch& from : saved) {
    for (const Pitch& to : page) {
      const Scale scale{to.across / from.across, to.down / from.down};
      if (differs(scale.x, scale.y, 0.3) || scale.x < 0.4 || scale.x > 2.5) continue;
      // Blur can join the parts of a mark, so its size is only a hint.
      const double error = 0.2 * std::abs(std::log(from.width * scale.x / to.width)) +
                           0.2 * std::abs(std::log(from.height * scale.y / to.height)) +
                           std::abs(std::log(scale.x / scale.y));
      guesses.push_back({scale, error});
    }
  }
  std::sort(guesses.begin(), guesses.end(), [](const Guess& a, const Guess& b) { return a.error < b.error; });
  std::vector<Scale> scales;
  for (const Guess& guess : guesses) {
    const bool known = std::any_of(scales.begin(), scales.end(), [&](Scale other) {
      return !differs(guess.scale.x, other.x, 0.015) && !differs(guess.scale.y, other.y, 0.015);
    });
    if (!known) scales.push_back(guess.scale);
    if (scales.size() == kScalesTried) break;
  }
  return scales;
}

// Every pair of marks that could be the same votes for the shift between the sheets. The page
// has its narrowest marks first.
std::vector<Peak> findShifts(const std::vector<PrintedMark>& saved, const std::vector<PrintedMark>& page,
                             Scale scale, double width, double height) {
  double savedWidth = 0;
  double savedHeight = 0;
  for (const PrintedMark& mark : saved) {
    savedWidth = std::max(savedWidth, mark.center.x * scale.x);
    savedHeight = std::max(savedHeight, mark.center.y * scale.y);
  }
  const int columns = static_cast<int>((savedWidth + width) / kVoteCell) + 4;
  const int rows = static_cast<int>((savedHeight + height) / kVoteCell) + 4;
  Raster<int> votes(columns, rows);
  for (const PrintedMark& from : saved) {
    const double like = from.width * scale.x;
    auto next = std::lower_bound(page.begin(), page.end(), like * (1 - kSizeTolerance) - kSizeSlack,
                                 [](const PrintedMark& mark, double least) { return mark.width < least; });
    for (; next != page.end() && next->width < (like + kSizeSlack) / (1 - kSizeTolerance); ++next) {
      const PrintedMark& to = *next;
      if (!isSameSize(from, to, scale)) continue;
      const int x = static_cast<int>((to.center.x - from.center.x * scale.x + savedWidth) / kVoteCell) + 1;
      const int y = static_cast<int>((to.center.y - from.center.y * scale.y + savedHeight) / kVoteCell) + 1;
      if (x > 0 && y > 0 && x < columns - 1 && y < rows - 1) ++votes.at(x, y);
    }
  }
  std::vector<Peak> peaks;
  for (int y = 1; y < rows - 1; ++y) {
    for (int x = 1; x < columns - 1; ++x) {
      int sum = 0;
      for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) sum += votes.at(x + dx, y + dy);
      }
      const Point shift{(x - 0.5) * kVoteCell - savedWidth, (y - 0.5) * kVoteCell - savedHeight};
      const auto near = std::find_if(peaks.begin(), peaks.end(), [&](const Peak& peak) {
        return std::abs(peak.shift.x - shift.x) < 2.5 * kVoteCell && std::abs(peak.shift.y - shift.y) < 2.5 * kVoteCell;
      });
      if (near != peaks.end()) {
        if (sum > near->votes) *near = {shift, sum};
      } else if (peaks.size() < kPeaks) {
        peaks.push_back({shift, sum});
      } else {
        const auto weakest = std::min_element(peaks.begin(), peaks.end(), [](const Peak& a, const Peak& b) { return a.votes < b.votes; });
        if (sum > weakest->votes) *weakest = {shift, sum};
      }
    }
  }
  return peaks;
}

SheetMap::Terms termsAt(double x, double y) {
  return {1, x, y, x * x, x * y, y * y, x * x * x, x * x * y, x * y * y, y * y * y};
}

// Finds the marks near a place without looking at all of them.
class MarkGrid {
 public:
  MarkGrid(const std::vector<PrintedMark>& marks, double width, double height)
      : marks_(marks),
        columns_(static_cast<int>(width / kCell) + 1),
        rows_(static_cast<int>(height / kCell) + 1),
        cells_(static_cast<std::size_t>(columns_) * static_cast<std::size_t>(rows_)) {
    for (std::size_t i = 0; i < marks.size(); ++i) {
      const int x = static_cast<int>(marks[i].center.x / kCell);
      const int y = static_cast<int>(marks[i].center.y / kCell);
      if (x >= 0 && y >= 0 && x < columns_ && y < rows_) cells_[index(x, y)].push_back(i);
    }
  }

  // The nearest mark of the right size, or nothing within `reach`.
  std::optional<std::size_t> nearest(Point at, const PrintedMark& like, Scale scale, double reach) const {
    std::optional<std::size_t> best;
    double shortest = reach;
    const int x0 = std::max(0, static_cast<int>((at.x - reach) / kCell));
    const int y0 = std::max(0, static_cast<int>((at.y - reach) / kCell));
    const int x1 = std::min(columns_ - 1, static_cast<int>((at.x + reach) / kCell));
    const int y1 = std::min(rows_ - 1, static_cast<int>((at.y + reach) / kCell));
    for (int y = y0; y <= y1; ++y) {
      for (int x = x0; x <= x1; ++x) {
        for (const std::size_t i : cells_[index(x, y)]) {
          const double distance = std::hypot(marks_[i].center.x - at.x, marks_[i].center.y - at.y);
          if (distance >= shortest || !isSameSize(like, marks_[i], scale)) continue;
          shortest = distance;
          best = i;
        }
      }
    }
    return best;
  }

 private:
  static constexpr double kCell = 32;
  std::size_t index(int x, int y) const {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(columns_) + static_cast<std::size_t>(x);
  }

  const std::vector<PrintedMark>& marks_;
  int columns_;
  int rows_;
  std::vector<std::vector<std::size_t>> cells_;
};

// Solves a small system with a positive diagonal in place.
template <std::size_t N>
bool solve(std::array<std::array<double, N + 2>, N>& system) {
  for (std::size_t column = 0; column < N; ++column) {
    std::size_t pivot = column;
    for (std::size_t row = column; row < N; ++row) {
      if (std::abs(system[row][column]) > std::abs(system[pivot][column])) pivot = row;
    }
    if (std::abs(system[pivot][column]) < 1e-12) return false;
    std::swap(system[pivot], system[column]);
    for (std::size_t row = 0; row < N; ++row) {
      if (row == column) continue;
      const double factor = system[row][column] / system[column][column];
      for (std::size_t k = column; k < N + 2; ++k) system[row][k] -= factor * system[column][k];
    }
  }
  for (std::size_t i = 0; i < N; ++i) {
    system[i][N] /= system[i][i];
    system[i][N + 1] /= system[i][i];
  }
  return true;
}

struct Fit {
  SheetMap map;
  std::vector<MarkPair> pairs;
};

// Pairs the marks that lie close together, bends the map to them, and repeats.
Fit fitSheet(const SavedLayout& saved, const std::vector<PrintedMark>& page, const MarkGrid& grid,
             const Start& start, Point middle, double reach) {
  struct Round {
    double reach;
    // Straight maps have 3 terms, bent ones 6 or 10.
    std::size_t terms;
  };
  constexpr std::array kRounds{Round{18, 3}, Round{14, 3},  Round{14, 6}, Round{12, 6}, Round{12, 6},
                               Round{10, 6}, Round{10, 10}, Round{8, 10}, Round{8, 10}, Round{6, 10},
                               Round{5, 10}, Round{4, 10}};
  constexpr std::size_t kStraightRounds = 2;
  constexpr double kStiffness = 0.02;

  SheetMap::Terms x{start.shift.x + middle.x * start.scale.x, reach * start.scale.x, 0, 0, 0, start.bend.x};
  SheetMap::Terms y{start.shift.y + middle.y * start.scale.y, 0, reach * start.scale.y, start.bend.y};
  Fit fit{SheetMap{middle, reach, x, y}, {}};
  const std::size_t first = start.bend.x == 0 && start.bend.y == 0 ? 0 : kStraightRounds;
  for (std::size_t i = first; i < kRounds.size(); ++i) {
    const Round& round = kRounds[i];
    fit.pairs.clear();
    std::array<std::array<double, SheetMap::kTerms + 2>, SheetMap::kTerms> system{};
    for (const PrintedMark& mark : saved.marks) {
      const Point expected = fit.map.applyRough(mark.center);
      const auto found = grid.nearest(expected, mark, start.scale, round.reach);
      if (!found) continue;
      const Point at = page[*found].center;
      fit.pairs.push_back({mark.center, at});
      const double ratio = std::hypot(at.x - expected.x, at.y - expected.y) / round.reach;
      const double weight = (1 - ratio * ratio) * (1 - ratio * ratio);
      const auto terms = termsAt((mark.center.x - middle.x) / reach, (mark.center.y - middle.y) / reach);
      for (std::size_t a = 0; a < round.terms; ++a) {
        for (std::size_t b = 0; b < round.terms; ++b) system[a][b] += weight * terms[a] * terms[b];
        system[a][SheetMap::kTerms] += weight * terms[a] * at.x;
        system[a][SheetMap::kTerms + 1] += weight * terms[a] * at.y;
      }
    }
    if (fit.pairs.size() < 12) return fit;
    const double count = static_cast<double>(fit.pairs.size());
    for (std::size_t a = 0; a < SheetMap::kTerms; ++a) {
      // Marks on a small part of the page must not bend the rest of it.
      if (a >= 3) system[a][a] += kStiffness * count * (a >= round.terms ? 1e6 : 1) * 0.01;
    }
    if (!solve<SheetMap::kTerms>(system)) return fit;
    for (std::size_t a = 0; a < SheetMap::kTerms; ++a) {
      x[a] = system[a][SheetMap::kTerms];
      y[a] = system[a][SheetMap::kTerms + 1];
    }
    fit.map = SheetMap{middle, reach, x, y};
  }
  return fit;
}

PrintedMark turnMark(const PrintedMark& mark, int turns, double width, double height) {
  PrintedMark result = mark;
  for (int i = 0; i < turns; ++i) {
    result = {{height - result.center.y, result.center.x}, result.height, result.width};
    std::swap(width, height);
  }
  return result;
}

// Tries ways to lay the saved sheet over the page and keeps the best one.
class Search {
 public:
  Search(const SavedLayout& saved, const std::vector<PrintedMark>& page, double width, double height)
      : saved_(saved), pitches_(findPitches(saved)) {
    for (const Pitch& pitch : findPitches(saved.marks)) pitches_.push_back(pitch);
    Rect area{saved.marks.front().center.x, saved.marks.front().center.y, 0, 0};
    for (const PrintedMark& mark : saved.marks) {
      area = {std::min(area.left, mark.center.x), std::min(area.top, mark.center.y),
              std::max(area.right, mark.center.x), std::max(area.bottom, mark.center.y)};
    }
    middle_ = {area.centerX(), area.centerY()};
    reach_ = std::max(area.width(), area.height()) / 2;
    findText();
    for (int turns = 0; turns < 4; ++turns) {
      std::vector<PrintedMark> marks;
      marks.reserve(page.size());
      for (const PrintedMark& mark : page) marks.push_back(turnMark(mark, turns, width, height));
      std::stable_sort(marks.begin(), marks.end(), [](const PrintedMark& a, const PrintedMark& b) { return a.width < b.width; });
      sides_.emplace_back(turns, std::move(marks), turns % 2 == 0 ? width : height, turns % 2 == 0 ? height : width);
    }
  }

  Alignment run() {
    for (const Side& side : sides_) {
      for (const Scale scale : findScales(pitches_, findPitches(side.marks))) tryScale(side, scale);
    }
    if (best_.found - best_.textFound < kFewestOptions * static_cast<double>(options_)) {
      // A small form may have no pitch to measure. Both photos show about the whole sheet, though.
      for (const Side& side : sides_) {
        for (double scale = 0.82; scale < 1.22; scale *= 1.015) tryScale(side, {scale, scale});
      }
    }
    if (best_.found > 0) {
      const Side& side = sides_[static_cast<std::size_t>(best_.turns)];
      const Start start = start_;
      for (const double bend : {-60.0, -30.0, 30.0, 60.0}) {
        tryStart(side, {start.scale, start.shift, {0, bend}});
        tryStart(side, {start.scale, start.shift, {bend, 0}});
      }
    }
    return std::move(best_);
  }

 private:
  // The page with one of its four sides up.
  struct Side {
    Side(int quarterTurns, std::vector<PrintedMark> turned, double w, double h)
        : turns(quarterTurns), marks(std::move(turned)), width(w), height(h), grid(marks, w, h) {}

    int turns;
    std::vector<PrintedMark> marks;
    double width;
    double height;
    MarkGrid grid;
  };

  static constexpr double kFewestOptions = 0.3;

  void findText() {
    std::vector<const Box*> places;
    for (const Question& question : saved_.layout.questions) {
      for (const Box& box : question.options) places.push_back(&box);
    }
    options_ = places.size();
    for (const NumberGrid& grid : saved_.layout.numberGrids) {
      for (const auto& column : grid.columns) {
        for (const Box& box : column) places.push_back(&box);
      }
    }
    for (const PrintedMark& mark : saved_.marks) {
      isText_.push_back(std::none_of(places.begin(), places.end(), [&](const Box* box) { return isInside(*box, mark.center); }));
    }
  }

  void tryScale(const Side& side, Scale scale) {
    for (const Peak& peak : findShifts(saved_.marks, side.marks, scale, side.width, side.height)) {
      tryStart(side, {scale, peak.shift});
    }
  }

  void tryStart(const Side& side, const Start& start) {
    Fit fit = fitSheet(saved_, side.marks, side.grid, start, middle_, reach_);
    Alignment found;
    found.turns = side.turns;
    found.map = fit.map;
    std::vector<bool> used(side.marks.size());
    for (std::size_t i = 0; i < saved_.marks.size(); ++i) {
      const PrintedMark& mark = saved_.marks[i];
      const auto match = side.grid.nearest(fit.map.applyRough(mark.center), mark, start.scale, kSameMark);
      if (!match || used[*match]) continue;
      used[*match] = true;
      ++found.found;
      found.textFound += isText_[i] ? 1 : 0;
    }
    const Point here = found.map.applyRough(middle_);
    const Point there = best_.map.applyRough(middle_);
    const bool isOther = found.turns != best_.turns || std::hypot(here.x - there.x, here.y - there.y) > 20;
    if (found.score() > best_.score()) {
      found.rivalFound = isOther ? best_.found : best_.rivalFound;
      found.rivalTextFound = isOther ? best_.textFound : best_.rivalTextFound;
      best_ = std::move(found);
      best_.map.follow(std::move(fit.pairs));
      start_ = start;
    } else if (isOther && found.score() > best_.rivalScore()) {
      best_.rivalFound = found.found;
      best_.rivalTextFound = found.textFound;
    }
  }

  const SavedLayout& saved_;
  std::vector<Pitch> pitches_;
  Point middle_{0, 0};
  double reach_ = 1;
  std::vector<bool> isText_;
  std::size_t options_ = 0;
  std::deque<Side> sides_;
  Alignment best_;
  Start start_{};
};

}

void SheetMap::follow(std::vector<MarkPair> pairs) { pairs_ = std::move(pairs); }

Point SheetMap::applyRough(Point saved) const {
  const Terms terms = termsAt((saved.x - middle_.x) / reach_, (saved.y - middle_.y) / reach_);
  Point result{0, 0};
  for (std::size_t i = 0; i < kTerms; ++i) result = {result.x + x_[i] * terms[i], result.y + y_[i] * terms[i]};
  return result;
}

// The average of how far the marks around this place lie beside the rough map.
Point SheetMap::correction(Point saved) const {
  constexpr double kNear = 70;
  // Counts as this many marks that lie exactly on the rough map.
  constexpr double kCaution = 1;
  double total = kCaution;
  Point sum{0, 0};
  for (const MarkPair& pair : pairs_) {
    const double dx = pair.saved.x - saved.x;
    const double dy = pair.saved.y - saved.y;
    const double distance = (dx * dx + dy * dy) / (kNear * kNear);
    if (distance > 9) continue;
    const Point rough = applyRough(pair.saved);
    const double weight = std::exp(-distance / 2);
    total += weight;
    sum = {sum.x + weight * (pair.page.x - rough.x), sum.y + weight * (pair.page.y - rough.y)};
  }
  return {sum.x / total, sum.y / total};
}

Point SheetMap::apply(Point saved) const {
  const Point rough = applyRough(saved);
  const Point more = correction(saved);
  return {rough.x + more.x, rough.y + more.y};
}

Box SheetMap::apply(const Box& saved) const {
  const Point more = correction({(saved.corners[0].x + saved.corners[2].x) / 2,
                                 (saved.corners[0].y + saved.corners[2].y) / 2});
  Box result;
  for (std::size_t i = 0; i < 4; ++i) {
    const Point rough = applyRough(saved.corners[i]);
    result.corners[i] = {rough.x + more.x, rough.y + more.y};
  }
  return result;
}

Alignment alignSheet(const SavedLayout& saved, const std::vector<PrintedMark>& page, double width,
                     double height) {
  if (saved.marks.empty() || page.empty()) return {};
  return Search(saved, page, width, height).run();
}

}
