#include "rows.hpp"

#include "image.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <optional>
#include <utility>

namespace butir::scanner {

namespace {

// The usual height of a letter in a bubble or square, relative to the frame.
constexpr double kFramedText = 0.5;
constexpr double kPlainLetterBox = 1.6;
constexpr double kSeenMatch = 0.55;
constexpr double kInkOfMark = 0.7;
constexpr double kExactSize = 0.1;
// An exact place is only moved if it is this many times further off.
constexpr double kExactTrust = 3;
// The columns are nearly upright once the sheet is flattened.
constexpr double kSteepestColumn = 0.05;
// How far a cell may lie from where the other cells expect it, in boxes.
constexpr double kCellTolerance = 0.1;
// Distances between rows of one block, in row steps.
constexpr double kLargestRowGap = 2.6;
constexpr double kRowStepTolerance = 0.12;
constexpr double kMovedRowTolerance = 0.25;
constexpr std::size_t kFewestLinePoints = 4;

struct Match {
  Point center;
  double correlation = -1;
};

// Slides the usual look of a column around a place and returns the best fit.
Match findLook(const Page& page, const Raster<std::uint8_t>& look, Point around, double reach) {
  const std::size_t count = look.pixels.size();
  const int total = std::accumulate(look.pixels.begin(), look.pixels.end(), 0);
  const int mean = total / static_cast<int>(count);
  std::vector<int> pattern(count);
  double patternEnergy = 0;
  for (std::size_t i = 0; i < count; ++i) {
    pattern[i] = look.pixels[i] - mean;
    patternEnergy += pattern[i] * pattern[i];
  }
  // The mean is rounded, so the pattern keeps a small sum of its own.
  const int patternSum = total - mean * static_cast<int>(count);
  Match best{around, -1};
  if (patternEnergy <= 0) return best;
  const int left = static_cast<int>(std::lround(around.x - look.width / 2.0));
  const int top = static_cast<int>(std::lround(around.y - look.height / 2.0));
  const int range = static_cast<int>(std::ceil(reach));
  int bestX = 0;
  int bestY = 0;
  const auto tryOffset = [&](int dx, int dy) {
    const int x0 = left + dx;
    const int y0 = top + dy;
    if (x0 < 0 || y0 < 0 || x0 + look.width > page.darkness.width ||
        y0 + look.height > page.darkness.height) {
      return;
    }
    int product = 0;
    int sum = 0;
    int squares = 0;
    for (int y = 0; y < look.height; ++y) {
      const std::uint8_t* in = page.darkness.row(y0 + y) + x0;
      const int* want = pattern.data() + static_cast<std::ptrdiff_t>(y) * look.width;
      for (int x = 0; x < look.width; ++x) {
        product += want[x] * in[x];
        sum += in[x];
        squares += in[x] * in[x];
      }
    }
    const double energy = squares - static_cast<double>(sum) * sum / static_cast<double>(count);
    if (energy <= 0) return;
    const double excess = product - static_cast<double>(sum) * patternSum / static_cast<double>(count);
    const double correlation = excess / std::sqrt(energy * patternEnergy);
    if (correlation <= best.correlation) return;
    best = {{x0 + look.width / 2.0, y0 + look.height / 2.0}, correlation};
    bestX = dx;
    bestY = dy;
  };
  // Every second offset first, then the ones around the best of them.
  for (int dy = -range; dy <= range; dy += 2) {
    for (int dx = -range; dx <= range; dx += 2) tryOffset(dx, dy);
  }
  const int nearX = bestX;
  const int nearY = bestY;
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) tryOffset(nearX + dx, nearY + dy);
  }
  return best;
}

std::ptrdiff_t countSeen(const Row& row) {
  return std::count_if(row.cells.begin(), row.cells.end(), [](const Cell& cell) { return cell.seen; });
}

// Follows the points nearest to `at`, and ignores up to about a third of them. The x of a
// point is its place along the line.
double robustLineAt(const std::vector<Point>& points, double at) {
  constexpr std::ptrdiff_t kNearest = 9;
  std::vector<Point> nearest = points;
  const std::ptrdiff_t count = std::min(kNearest, std::ssize(nearest));
  std::partial_sort(nearest.begin(), nearest.begin() + count, nearest.end(),
                    [at](Point a, Point b) { return std::abs(a.x - at) < std::abs(b.x - at); });
  nearest.resize(static_cast<std::size_t>(count));
  std::vector<double> slopes;
  for (std::size_t i = 0; i < nearest.size(); ++i) {
    for (std::size_t j = i + 1; j < nearest.size(); ++j) {
      const double run = nearest[j].x - nearest[i].x;
      if (run != 0) slopes.push_back((nearest[j].y - nearest[i].y) / run);
    }
  }
  const double slope = median(slopes);
  std::vector<double> values;
  for (const Point& point : nearest) values.push_back(point.y + slope * (at - point.x));
  return median(values);
}

class BlockBuilder {
 public:
  BlockBuilder(const Page& page, const LetterRun& run, double rowStep) : page_(page), run_(run), slope_(findSlope(run.columns)) {
    block_.rowStep = rowStep;
    std::vector<double> heights;
    for (const Column& column : run.columns) {
      const int width = static_cast<int>(std::ceil(column.width * 1.15)) + 1;
      const int height = static_cast<int>(std::ceil(column.height * 1.15)) + 1;
      looks_.push_back(typicalLook(page, column.marks, width, height));
      heights.push_back(column.height);
      size_ = std::max(size_, column.size());
      std::vector<double> drops;
      for (std::size_t i = 0; i < column.marks.size(); ++i) {
        drops.push_back(column.marks[i].y - run.columns.front().marks[i].y);
      }
      drops_.push_back(median(drops));
    }
    block_.openEnd = run.openEnd;
    block_.optionStep = run.columns[1].x - run.columns[0].x;
    if (run.place == LetterPlace::kPlain) {
      block_.boxWidth = block_.boxHeight = kPlainLetterBox * median(heights);
    } else {
      std::vector<double> widths;
      for (const Column& column : run.columns) widths.push_back(column.width);
      block_.boxWidth = median(widths);
      block_.boxHeight = median(heights);
    }
    block_.textHeight = run.place == LetterPlace::kPlain ? median(heights) : kFramedText * size_;
  }

  Block build() {
    for (const double y : proposedRows()) {
      std::optional<Row> row = readRow(y, 0.5);
      if (!row) continue;
      if (!block_.rows.empty() && row->y - block_.rows.back().y < size_ * 2 * kAlignment) {
        if (countSeen(*row) > countSeen(block_.rows.back())) block_.rows.back() = std::move(*row);
        continue;
      }
      block_.rows.push_back(std::move(*row));
    }
    if (block_.rows.size() < 2) return block_;
    std::vector<double> steps;
    for (std::size_t i = 1; i < block_.rows.size(); ++i) {
      steps.push_back(block_.rows[i].y - block_.rows[i - 1].y);
    }
    const double step = median(steps);
    if (block_.rowStep == 0 || similar(step, block_.rowStep)) block_.rowStep = step;
    dropStrayRows();
    findNumberPlace();
    fillGaps();
    extend(-1);
    extend(1);
    settleRows();
    settleCells();
    if (run_.place != LetterPlace::kPlain) shiftToFrames();
    return block_;
  }

 private:
  // The heights where any of the columns has a mark.
  std::vector<double> proposedRows() const {
    std::vector<double> heights;
    for (std::size_t c = 0; c < run_.columns.size(); ++c) {
      const Column& column = run_.columns[c];
      for (const Mark& mark : page_.marks) {
        if (std::abs(mark.box.centerX() - columnX(column, mark.box.centerY())) <
                size_ * kAlignment &&
            similar(mark.size(), column.size())) {
          heights.push_back(mark.box.centerY() - drops_[c]);
        }
      }
    }
    std::sort(heights.begin(), heights.end());
    std::vector<double> rows;
    for (std::size_t i = 0; i < heights.size();) {
      std::size_t end = i;
      while (end < heights.size() && heights[end] - heights[i] < size_ * 2 * kAlignment) ++end;
      rows.push_back(heights[i + (end - i) / 2]);
      i = end;
    }
    return rows;
  }

  // Where a column passes at a height. A straight line removes wrong marks first, and the
  // nearest marks then follow the bend of the paper.
  double columnX(const Column& column, double y) const {
    const std::vector<Point>& marks = column.marks;
    std::vector<double> offsets;
    for (const Point& mark : marks) offsets.push_back(mark.x - slope_ * mark.y);
    const double offset = median(offsets);
    std::vector<std::pair<double, double>> nearest;
    for (std::size_t i = 0; i < marks.size(); ++i) {
      if (std::abs(offsets[i] - offset) > column.size() * kAlignment) continue;
      nearest.emplace_back(std::abs(marks[i].y - y), offsets[i]);
    }
    const auto count = std::min<std::ptrdiff_t>(std::ssize(nearest), 6);
    std::partial_sort(nearest.begin(), nearest.begin() + count, nearest.end());
    offsets.clear();
    for (std::ptrdiff_t i = 0; i < count; ++i) offsets.push_back(nearest[static_cast<std::size_t>(i)].second);
    return slope_ * y + (offsets.empty() ? offset : median(offsets));
  }

  Cell readCell(std::size_t c, double y) const {
    const Column& column = run_.columns[c];
    const Point expected{columnX(column, y), y + drops_[c]};
    const Match match = findLook(page_, looks_[c], expected, size_ * kAlignment);
    const bool looksRight = match.correlation >= kSeenMatch;
    if (const Mark* mark = findMarkNear(page_, expected, column.width, column.height)) {
      const Point center{mark->box.centerX(), mark->box.centerY()};
      const bool isPlain = run_.place == LetterPlace::kPlain;
      const double width = isPlain ? column.width : block_.boxWidth;
      const double height = isPlain ? column.height : block_.boxHeight;
      const bool isExact = looksRight &&
                           std::hypot(match.center.x - center.x, match.center.y - center.y) <=
                               2 * kExactSize * size_ &&
                           std::abs(mark->box.width() - width) <= kExactSize * size_ &&
                           std::abs(mark->box.height() - height) <= kExactSize * size_;
      // A filled bubble keeps its size. A plain letter must look like the letter.
      if (!isPlain) return {center, true, isExact, 1};
      if (isExact) return {center, true, true, 1};
    }
    if (looksRight) return {match.center, true, false, 1};
    return {expected, false, false, inkAt(expected, looks_[c])};
  }

  double inkAt(Point center, const Raster<std::uint8_t>& look) const {
    const Raster<std::uint8_t> here = typicalLook(page_, {center}, look.width, look.height);
    const auto sum = [](const Raster<std::uint8_t>& image) {
      return std::accumulate(image.pixels.begin(), image.pixels.end(), 0.0);
    };
    const double usual = sum(look);
    return usual > 0 ? sum(here) / usual : 0;
  }

  std::optional<Row> readRow(double y, double share) const {
    Row row{y, {}};
    std::vector<double> heights;
    for (std::size_t c = 0; c < run_.columns.size(); ++c) {
      row.cells.push_back(readCell(c, y));
      if (row.cells.back().seen) heights.push_back(row.cells.back().center.y - drops_[c]);
    }
    if (static_cast<double>(heights.size()) < share * static_cast<double>(row.cells.size())) {
      return std::nullopt;
    }
    std::vector<double> exact;
    for (std::size_t c = 0; c < row.cells.size(); ++c) {
      if (row.cells[c].exact) exact.push_back(row.cells[c].center.y - drops_[c]);
    }
    if (!heights.empty()) row.y = median(exact.empty() ? heights : exact);
    for (std::size_t c = 0; c < row.cells.size(); ++c) {
      if (!row.cells[c].seen) row.cells[c].center.y = row.y + drops_[c];
    }
    return row;
  }

  // Text above or below a block can line up with it by chance. Groups of rows that are far
  // from the largest group do not belong to the block, nor do single rows with weak marks.
  void dropStrayRows() {
    std::vector<std::vector<Row>> groups;
    for (Row& row : block_.rows) {
      if (groups.empty() || row.y - groups.back().back().y > kLargestRowGap * block_.rowStep) {
        groups.emplace_back();
      }
      groups.back().push_back(std::move(row));
    }
    block_.rows = std::move(*std::max_element(
        groups.begin(), groups.end(),
        [](const auto& a, const auto& b) { return a.size() < b.size(); }));
    const auto isStray = [&](const Row& row, const Row& next) {
      const double gap = std::abs(row.y - next.y) / block_.rowStep;
      return std::abs(gap - 1) > kRowStepTolerance && 4 * countSeen(row) < 3 * std::ssize(row.cells);
    };
    while (block_.rows.size() > 1 && isStray(block_.rows[0], block_.rows[1])) {
      block_.rows.erase(block_.rows.begin());
    }
    while (block_.rows.size() > 1 &&
           isStray(block_.rows.back(), block_.rows[block_.rows.size() - 2])) {
      block_.rows.pop_back();
    }
  }

  // Learns where the question numbers of this block end, to notice rows whose options are
  // hidden under pen marks.
  void findNumberPlace() {
    std::vector<double> rights;
    std::vector<double> heights;
    for (const Row& row : block_.rows) {
      const Rect* nearest = nullptr;
      const double optionX = row.cells.front().center.x;
      for (const Component& component : page_.components) {
        const Rect& box = component.box;
        if (std::abs(box.centerY() - row.y) > size_ * kAlignment || box.right > optionX - size_ / 2 ||
            box.right < optionX - kNumberReach * block_.optionStep ||
            box.height() < size_ * 0.3 || box.height() > size_ * 1.3) {
          continue;
        }
        if (nearest == nullptr || box.right > nearest->right) nearest = &box;
      }
      if (nearest == nullptr) continue;
      rights.push_back(optionX - nearest->right);
      heights.push_back(nearest->height());
    }
    if (rights.size() * 2 < block_.rows.size()) return;
    block_.numberGap = median(rights);
    numberHeight_ = block_.textHeight = median(heights);
  }

  // How much all columns of the block lean. One column alone can be misled by pen marks.
  static double findSlope(const std::vector<Column>& columns) {
    std::vector<double> slopes;
    for (const Column& column : columns) {
      const std::size_t half = column.marks.size() / 2;
      for (std::size_t i = 0; i + half < column.marks.size() && half > 0; ++i) {
        const double dy = column.marks[i + half].y - column.marks[i].y;
        if (dy > 0) slopes.push_back((column.marks[i + half].x - column.marks[i].x) / dy);
      }
    }
    return std::clamp(median(slopes), -kSteepestColumn, kSteepestColumn);
  }

  bool hasNumber(double y) const {
    if (numberHeight_ == 0) return false;
    const double right = columnX(run_.columns.front(), y) - block_.numberGap;
    return std::any_of(page_.components.begin(), page_.components.end(), [&](const Component& component) {
      const Rect& box = component.box;
      return std::abs(box.centerY() - y) < size_ * kAlignment &&
             std::abs(box.right - right) < size_ * kAlignment && similar(box.height(), numberHeight_);
    });
  }

  // A numbered row whose options are mostly under pen marks.
  std::optional<Row> readHiddenRow(double y) const {
    if (!hasNumber(y)) return std::nullopt;
    std::optional<Row> row = readRow(y, 0);
    const bool isInked = std::all_of(row->cells.begin(), row->cells.end(),
                                     [](const Cell& cell) { return cell.ink >= kInkOfMark; });
    return isInked ? row : std::nullopt;
  }

  void fillGaps() {
    std::vector<Row> filled{block_.rows.front()};
    for (std::size_t i = 1; i < block_.rows.size(); ++i) {
      const double start = block_.rows[i - 1].y;
      const double gap = block_.rows[i].y - start;
      const int steps = static_cast<int>(std::lround(gap / block_.rowStep));
      if (steps > 1 && std::abs(gap / steps - block_.rowStep) < kRowStepTolerance * block_.rowStep) {
        for (int k = 1; k < steps; ++k) {
          const double y = start + gap * k / steps;
          std::optional<Row> row = readRow(y, 0.25);
          if (!row) row = readHiddenRow(y);
          if (row) {
            filled.push_back(std::move(*row));
          }
        }
      }
      filled.push_back(block_.rows[i]);
    }
    block_.rows = std::move(filled);
  }

  void extend(int direction) {
    for (;;) {
      const double end = direction < 0 ? block_.rows.front().y : block_.rows.back().y;
      const double y = end + direction * block_.rowStep;
      std::optional<Row> row = readRow(y, 0.5);
      if (!row) row = readHiddenRow(y);
      if (!row || std::abs(row->y - end) < block_.rowStep * 0.5) return;
      block_.rows.insert(direction < 0 ? block_.rows.begin() : block_.rows.end(), std::move(*row));
    }
  }

  // Rows of one group stand at even steps. A row that does not was moved by pen marks, unless
  // two of its options are clear of them. Then the paper bends there.
  void settleRows() {
    std::vector<Row>& rows = block_.rows;
    const double limit = block_.boxHeight * kCellTolerance;
    for (std::size_t start = 0; start < rows.size();) {
      std::vector<Point> steps{{0, rows[start].y}};
      std::size_t end = start + 1;
      while (end < rows.size() && std::abs((rows[end].y - rows[end - 1].y) / block_.rowStep - 1) <
                                      kMovedRowTolerance) {
        steps.push_back({static_cast<double>(end - start), rows[end].y});
        ++end;
      }
      for (std::size_t r = start; r < end && steps.size() >= kFewestLinePoints; ++r) {
        const double expected = robustLineAt(steps, static_cast<double>(r - start));
        if (std::abs(expected - rows[r].y) < limit || countExact(rows[r]) >= 2) continue;
        for (Cell& cell : rows[r].cells) cell.center.y += expected - rows[r].y;
        rows[r].y = expected;
      }
      start = end;
    }
  }

  // How much lower each column stands than its row, from the cells whose place is exact.
  std::vector<double> findDrops() const {
    std::vector<Point> known;
    std::vector<double> all;
    for (std::size_t c = 0; c < run_.columns.size(); ++c) {
      std::vector<double> drops;
      for (const Row& row : block_.rows) {
        if (row.cells[c].exact) drops.push_back(row.cells[c].center.y - row.y);
      }
      if (!drops.empty()) known.push_back({static_cast<double>(c), median(drops)});
    }
    for (std::size_t c = 0; c < run_.columns.size(); ++c) {
      all.push_back(known.empty() ? drops_[c] : robustLineAt(known, static_cast<double>(c)));
    }
    return all;
  }

  static std::ptrdiff_t countExact(const Row& row) {
    return std::count_if(row.cells.begin(), row.cells.end(), [](const Cell& cell) { return cell.exact; });
  }

  std::size_t countExact(std::size_t c) const {
    return static_cast<std::size_t>(
        std::count_if(block_.rows.begin(), block_.rows.end(),
                      [&](const Row& row) { return row.cells[c].exact; }));
  }

  // Where a column passes at a height, from the cells of the finished rows.
  double settledX(std::size_t c, double y) const {
    const std::vector<Row>& rows = block_.rows;
    const std::size_t exact = countExact(c);
    // The height comes first in these points, as the line runs downward.
    std::vector<Point> places;
    for (const Row& row : rows) {
      const Cell& cell = row.cells[c];
      if (exact >= kFewestLinePoints ? cell.exact : cell.seen) places.push_back({row.y, cell.center.x});
    }
    if (places.size() >= kFewestLinePoints) return robustLineAt(places, y);
    std::vector<double> xs;
    for (const Row& row : rows) {
      if (row.cells[c].exact) xs.push_back(row.cells[c].center.x + slope_ * (y - row.y));
    }
    return xs.empty() ? columnX(run_.columns[c], y) : median(xs);
  }

  // A cell far from where its neighbours say it is was caught by a pen stroke.
  void settleCells() {
    const double limit = std::max(block_.boxWidth, block_.boxHeight) * kCellTolerance;
    const std::vector<double> drops = findDrops();
    std::vector<Row> settled = block_.rows;
    for (Row& row : settled) {
      for (std::size_t c = 0; c < row.cells.size(); ++c) {
        Point& center = row.cells[c].center;
        const Point expected{settledX(c, row.y), row.y + drops[c]};
        const double allowed = row.cells[c].exact ? kExactTrust * limit : limit;
        // Without a line of exact places, nothing is more certain than one of them.
        const bool isFixed = row.cells[c].exact && countExact(c) < kFewestLinePoints;
        if (!isFixed && std::abs(center.x - expected.x) > allowed) center.x = expected.x;
        if (std::abs(center.y - expected.y) > allowed) center.y = expected.y;
      }
    }
    block_.rows = std::move(settled);
  }

  // Where a column was hard to follow, whole rows can stand beside their frames. One frame can
  // be a pen stroke, but two that are off by the same distance show where the row really is.
  void shiftToFrames() {
    const double same = kExactSize * size_;
    for (Row& row : block_.rows) {
      std::vector<Point> shifts;
      for (const Cell& cell : row.cells) {
        for (const Mark& mark : page_.marks) {
          const Point shift{mark.box.centerX() - cell.center.x, mark.box.centerY() - cell.center.y};
          if (std::abs(shift.x) < block_.boxWidth / 2 && std::abs(shift.y) < block_.boxHeight / 2 &&
              std::abs(mark.box.width() - block_.boxWidth) <= same &&
              std::abs(mark.box.height() - block_.boxHeight) <= same) {
            shifts.push_back(shift);
            break;
          }
        }
      }
      for (const Point shift : shifts) {
        const auto agreeing = std::count_if(shifts.begin(), shifts.end(), [&](Point other) {
          return std::hypot(other.x - shift.x, other.y - shift.y) <= same;
        });
        if (std::hypot(shift.x, shift.y) <= same || agreeing < 2 || agreeing * 2 <= std::ssize(shifts)) continue;
        for (Cell& cell : row.cells) cell.center = {cell.center.x + shift.x, cell.center.y + shift.y};
        row.y += shift.y;
        break;
      }
    }
  }

  const Page& page_;
  const LetterRun& run_;
  std::vector<Raster<std::uint8_t>> looks_;
  // How much lower each column is than the first one, where the paper bends.
  std::vector<double> drops_;
  double slope_ = 0;
  double size_ = 0;
  // How tall the question numbers are, or 0 if there are none.
  double numberHeight_ = 0;
  Block block_;
};

}

const Mark* findMarkNear(const Page& page, Point place, double width, double height) {
  const double reach = std::max(width, height) * kAlignment;
  for (const Mark& mark : page.marks) {
    if (std::abs(mark.box.centerX() - place.x) <= reach &&
        std::abs(mark.box.centerY() - place.y) <= reach && similar(mark.box.width(), width) &&
        similar(mark.box.height(), height)) {
      return &mark;
    }
  }
  return nullptr;
}

Block buildBlock(const Page& page, const LetterRun& run, double rowStep) {
  return BlockBuilder(page, run, rowStep).build();
}

}
