#include "fields.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace butir::scanner {

namespace {

// All distances are relative to the usual height of the printed text.
constexpr double kLargestDot = 0.4;
constexpr double kDotGap = 1.3;
constexpr double kLineDrift = 0.2;
constexpr double kShortestBlank = 4;
constexpr double kWritingAbove = 1.6;
constexpr double kLabelReach = 25;
constexpr double kLabelGap = 9;
constexpr double kWordGap = 1.2;
constexpr double kAfterColon = 0.4;
constexpr double kShortestLabelCell = 1.5;
constexpr double kTallestCell = 6;
constexpr double kHiddenRule = 8;
constexpr double kSpeckDistance = 1.5;
constexpr int kFewestLabelLetters = 3;
// The share of a gap in a line that writing must cover to explain the gap.
constexpr double kCoveredGap = 0.5;
constexpr double kSolidShare = 0.8;
constexpr double kEvenDots = 0.35;
constexpr double kEvenShare = 0.7;

struct Line {
  Point left;
  Point right;
  // How much of the line is solid, and the steps between its dots.
  double solid = 0;
  std::vector<double> steps{};

  double length() const { return right.x - left.x; }
  double yAt(double x) const {
    if (length() <= 0) return left.y;
    return left.y + (right.y - left.y) * std::clamp((x - left.x) / length(), 0.0, 1.0);
  }
};

// The middle of the rule pixels in a few columns, which is where the line really ends.
double middleOf(const Raster<std::uint8_t>& rules, const Rect& box, double fromX, double toX) {
  double sum = 0;
  int count = 0;
  for (int x = static_cast<int>(fromX); x < toX; ++x) {
    for (int y = static_cast<int>(box.top); y < box.bottom; ++y) {
      if (rules.at(x, y) == 0) continue;
      sum += y + 0.5;
      ++count;
    }
  }
  return count == 0 ? box.centerY() : sum / count;
}

Line toLine(const Raster<std::uint8_t>& rules, const Rect& box) {
  const double end = std::min(box.width(), 8.0);
  return {{box.left, middleOf(rules, box, box.left, box.left + end)},
          {box.right, middleOf(rules, box, box.right - end, box.right)},
          box.width()};
}

class BlankFinder {
 public:
  BlankFinder(const Page& page, const std::vector<Block>& blocks,
              const std::vector<DigitGrid>& grids)
      : page_(page) {
    std::vector<double> heights;
    for (const Block& block : blocks) {
      taken_.push_back(areaOf(block));
      heights.push_back(block.textHeight);
    }
    text_ = std::max(6.0, median(heights));
    for (const DigitGrid& grid : grids) taken_.push_back(grid.area());
    for (const Component& component : page.components) {
      const Rect& box = component.box;
      if (std::max(box.width(), box.height()) <= kLargestDot * text_) {
        dots_.push_back(box);
      } else if (box.height() < 4 * text_) {
        writing_.push_back(box);
      }
    }
    const auto byLeft = [](const Rect& a, const Rect& b) { return a.left < b.left; };
    std::sort(dots_.begin(), dots_.end(), byLeft);
    std::sort(writing_.begin(), writing_.end(), byLeft);
    findColons();
  }

  std::vector<WritingBlank> find() {
    const std::vector<WritingBlank> cells = findCells();
    std::vector<WritingBlank> blanks = cells;
    for (const Line& line : findLines()) {
      if (line.length() < kShortestBlank * text_ || isTaken(line)) continue;
      const bool isCellBorder = std::any_of(cells.begin(), cells.end(), [&](const WritingBlank& blank) {
        return line.left.x < blank.right.x && line.right.x > blank.left.x &&
               line.left.y > blank.left.y - blank.height - text_ && line.left.y < blank.left.y + text_;
      });
      if (isCellBorder || !hasLabel(line) || isAmongSpecks(line)) continue;
      blanks.push_back({line.left, line.right, kWritingAbove * text_});
    }
    return blanks;
  }

 private:
  static Rect areaOf(const Block& block) {
    const Point first = block.rows.front().cells.front().center;
    const Point last = block.rows.back().cells.back().center;
    // The numbers on the left belong to the block too.
    return {first.x - 2 * std::max(block.optionStep, block.boxWidth), first.y - block.boxHeight * 0.6,
            last.x + block.boxWidth, last.y + block.boxHeight * 0.6};
  }

  bool isTaken(const Line& line) const {
    return std::any_of(taken_.begin(), taken_.end(), [&](const Rect& area) {
      return line.left.x < area.right && line.right.x > area.left && line.left.y > area.top &&
             line.left.y < area.bottom;
    });
  }

  void findColons() {
    for (std::size_t i = 0; i < dots_.size(); ++i) {
      for (std::size_t j = i + 1; j < dots_.size() && dots_[j].left - dots_[i].left < text_ * 0.25; ++j) {
        const double distance = std::abs(dots_[i].centerY() - dots_[j].centerY());
        if (distance < 0.3 * text_ || distance > 0.9 * text_) continue;
        colons_.push_back({std::min(dots_[i].left, dots_[j].left), std::min(dots_[i].top, dots_[j].top),
                           std::max(dots_[i].right, dots_[j].right),
                           std::max(dots_[i].bottom, dots_[j].bottom)});
      }
    }
  }

  // Below a real blank the paper is empty. Noise beside the sheet goes on everywhere.
  bool isAmongSpecks(const Line& line) const {
    const auto isBelow = [&](const Rect& box) {
      const double depth = box.centerY() - line.yAt(box.centerX());
      return box.left > line.left.x && box.right < line.right.x && depth > 0.4 * text_ && depth < text_;
    };
    const auto specks = std::count_if(dots_.begin(), dots_.end(), isBelow) +
                        std::count_if(writing_.begin(), writing_.end(), isBelow);
    return static_cast<double>(specks) > line.length() / (kSpeckDistance * text_);
  }

  bool hasColon(double fromX, double toX, double y) const {
    return std::any_of(colons_.begin(), colons_.end(), [&](const Rect& colon) {
      return colon.left >= fromX && colon.right <= toX && std::abs(colon.bottom - y) < 0.6 * text_;
    });
  }

  // Writing on a line hides its dots. This tells whether writing explains a gap.
  bool isCovered(const Line& before, const Line& after) const {
    const double gap = after.left.x - before.right.x;
    double covered = 0;
    double reached = before.right.x;
    for (const Rect& box : writing_) {
      if (box.left > after.left.x) break;
      if (box.right < reached || box.bottom < before.right.y - 0.8 * text_ ||
          box.top > before.right.y + 0.3 * text_ || box.height() > 3 * text_) {
        continue;
      }
      covered += std::min(box.right, after.left.x) - std::max(box.left, reached);
      reached = std::max(reached, box.right);
    }
    return covered >= kCoveredGap * gap && !hasColon(before.right.x - 1, after.left.x + 1, before.right.y);
  }

  // Specks and wood grain can line up too, but not with even steps.
  static bool isPrinted(const Line& line) {
    if (line.solid > kSolidShare * line.length()) return true;
    const double step = median(line.steps);
    const auto even = std::count_if(line.steps.begin(), line.steps.end(), [&](double other) {
      return std::abs(other - step) <= std::max(1.5, kEvenDots * step);
    });
    return static_cast<double>(even) >= kEvenShare * static_cast<double>(line.steps.size());
  }

  // Joins dots and pieces of rules that continue each other.
  std::vector<Line> findLines() const {
    std::vector<Line> pieces;
    for (const Component& component : findComponents(page_.rules.horizontal)) {
      if (component.box.width() > component.box.height()) {
        pieces.push_back(toLine(page_.rules.horizontal, component.box));
      }
    }
    for (const Rect& dot : dots_) pieces.push_back({{dot.left, dot.centerY()}, {dot.right, dot.centerY()}});
    std::sort(pieces.begin(), pieces.end(),
              [](const Line& a, const Line& b) { return a.left.x < b.left.x; });
    std::vector<Line> open;
    std::vector<Line> closed;
    const auto isLine = [&](const Line& line) { return line.length() > 1.5 * text_ && isPrinted(line); };
    for (const Line& piece : pieces) {
      Line* best = nullptr;
      for (Line& line : open) {
        const double gap = piece.left.x - line.right.x;
        if (gap > kDotGap * text_ || std::abs(piece.left.y - line.right.y) > kLineDrift * text_) continue;
        if (best == nullptr || std::abs(piece.left.y - line.right.y) <
                                   std::abs(piece.left.y - best->right.y)) {
          best = &line;
        }
      }
      if (best == nullptr) {
        open.push_back(piece);
      } else if (piece.right.x > best->right.x) {
        best->steps.push_back(piece.left.x - best->right.x);
        best->solid += piece.solid;
        best->right = piece.right;
      }
      for (std::size_t i = open.size(); i-- > 0;) {
        if (piece.left.x - open[i].right.x <= kDotGap * text_) continue;
        if (isLine(open[i])) closed.push_back(open[i]);
        open.erase(open.begin() + static_cast<std::ptrdiff_t>(i));
      }
    }
    for (const Line& line : open) {
      if (isLine(line)) closed.push_back(line);
    }
    return joinUnderWriting(std::move(closed));
  }

  std::vector<Line> joinUnderWriting(std::vector<Line> lines) const {
    std::sort(lines.begin(), lines.end(),
              [](const Line& a, const Line& b) { return a.left.x < b.left.x; });
    std::vector<Line> joined;
    for (const Line& line : lines) {
      Line* before = nullptr;
      for (Line& candidate : joined) {
        if (candidate.right.x <= line.left.x &&
            std::abs(candidate.right.y - line.left.y) < 0.4 * text_ && isCovered(candidate, line)) {
          before = &candidate;
        }
      }
      if (before != nullptr) {
        before->right = line.right;
      } else {
        joined.push_back(line);
      }
    }
    for (Line& line : joined) line.left.x = startUnderWriting(line);
    return joined;
  }

  // Writing can hide the start of a line. The line then starts after the colon.
  double startUnderWriting(const Line& line) const {
    const Rect* nearest = nullptr;
    for (const Rect& colon : colons_) {
      if (colon.right > line.left.x || std::abs(colon.bottom - line.left.y) > 0.6 * text_) continue;
      if (nearest == nullptr || colon.right > nearest->right) nearest = &colon;
    }
    if (nearest == nullptr) return line.left.x;
    const double start = nearest->right + kAfterColon * text_;
    const Line before{{nearest->left, line.left.y}, {start, line.left.y}};
    return start < line.left.x && isCovered(before, line) ? start : line.left.x;
  }

  // The nearest printed words left of the line, such as "Nama :". "1." is not enough.
  bool hasLabel(const Line& line) const {
    int letters = 0;
    double reached = line.left.x;
    double allowedGap = kLabelGap * text_;
    for (std::size_t i = writing_.size(); i-- > 0;) {
      const Rect& box = writing_[i];
      if (box.right > line.left.x + 0.2 * text_) continue;
      if (box.right < line.left.x - kLabelReach * text_) break;
      if (box.bottom < line.left.y - 0.7 * text_ || box.top > line.left.y ||
          box.bottom > line.left.y + 0.7 * text_ || box.height() > 2 * text_ ||
          box.height() < 0.6 * text_) {
        continue;
      }
      if (box.right < reached - allowedGap) break;
      // Blurred letters touch, so a wide shape counts as several.
      letters += std::max(1, static_cast<int>(std::lround(box.width() / box.height())));
      reached = std::min(reached, box.left);
      allowedGap = kWordGap * text_;
    }
    return letters >= kFewestLabelLetters;
  }

  struct Upright {
    double x;
    double top;
    double bottom;
  };

  // Cells of a table with a label in the first column and an empty cell beside it.
  std::vector<WritingBlank> findCells() const {
    std::vector<Upright> uprights;
    for (const Component& component : findComponents(page_.rules.vertical)) {
      if (component.box.height() < text_) continue;
      uprights.push_back({component.box.centerX(), component.box.top, component.box.bottom});
    }
    std::vector<Line> levels;
    for (const Line& line : findRuleLines()) {
      if (line.length() >= kShortestBlank * text_) levels.push_back(line);
    }
    std::vector<WritingBlank> blanks;
    for (const Upright& middle : uprights) {
      // The levels that touch this upright, from top to bottom.
      std::vector<const Line*> touching;
      for (const Line& level : levels) {
        const double y = level.yAt(middle.x);
        if (level.left.x < middle.x - kShortestLabelCell * text_ && level.right.x > middle.x + text_ &&
            y > middle.top - text_ && y < middle.bottom + text_) {
          touching.push_back(&level);
        }
      }
      std::sort(touching.begin(), touching.end(), [&](const Line* a, const Line* b) {
        return a->yAt(middle.x) < b->yAt(middle.x);
      });
      for (std::size_t i = 1; i < touching.size(); ++i) {
        if (const auto cell = readCell(uprights, middle, *touching[i - 1], *touching[i])) {
          blanks.push_back(*cell);
        }
      }
    }
    return blanks;
  }

  std::optional<WritingBlank> readCell(const std::vector<Upright>& uprights, const Upright& middle,
                                       const Line& top, const Line& bottom) const {
    const double height = bottom.yAt(middle.x) - top.yAt(middle.x);
    if (height < text_ || height > kTallestCell * text_) return std::nullopt;
    const double centerY = (bottom.yAt(middle.x) + top.yAt(middle.x)) / 2;
    // The strokes of tall handwriting are shorter than the cell.
    const auto spansCell = [&](const Upright& upright) {
      return upright.top < centerY - 0.35 * height && upright.bottom > centerY + 0.35 * height;
    };
    if (!spansCell(middle)) return std::nullopt;
    double left = std::max(top.left.x, bottom.left.x);
    double right = std::min(top.right.x, bottom.right.x);
    for (const Upright& other : uprights) {
      if (!spansCell(other)) continue;
      if (other.x < middle.x - text_ / 2) left = std::max(left, other.x);
      if (other.x > middle.x + text_ / 2) right = std::min(right, other.x);
    }
    if (right - middle.x < kShortestBlank * text_ || right - middle.x < height) return std::nullopt;
    const Line line{{middle.x, bottom.yAt(middle.x)}, {right, bottom.yAt(right)}};
    if (isTaken({{line.left.x, centerY}, {line.right.x, centerY}})) return std::nullopt;
    int letters = 0;
    for (const Rect& box : writing_) {
      if (box.left < left || box.right > middle.x + 0.2 * text_ || box.centerY() < centerY - height / 2 ||
          box.centerY() > centerY + height / 2) {
        continue;
      }
      letters += std::max(1, static_cast<int>(std::lround(box.width() / box.height())));
    }
    if (letters < kFewestLabelLetters) return std::nullopt;
    return WritingBlank{line.left, line.right, height};
  }

  // Table borders, joined where they cross each other and where writing touches them.
  std::vector<Line> findRuleLines() const {
    std::vector<Line> pieces;
    for (const Component& component : findComponents(page_.rules.horizontal)) {
      if (component.box.width() > text_ / 2) pieces.push_back(toLine(page_.rules.horizontal, component.box));
    }
    std::sort(pieces.begin(), pieces.end(),
              [](const Line& a, const Line& b) { return a.left.x < b.left.x; });
    std::vector<Line> lines;
    for (const Line& piece : pieces) {
      const auto before = std::find_if(lines.begin(), lines.end(), [&](const Line& line) {
        const double gap = piece.left.x - line.right.x;
        return gap > -text_ && gap < kHiddenRule * text_ &&
               std::abs(piece.left.y - line.right.y) < 0.3 * text_;
      });
      if (before == lines.end()) {
        lines.push_back(piece);
      } else {
        before->right = piece.right;
      }
    }
    return lines;
  }

  const Page& page_;
  double text_ = 0;
  std::vector<Rect> taken_;
  std::vector<Rect> dots_;
  std::vector<Rect> writing_;
  std::vector<Rect> colons_;
};

}

std::vector<WritingBlank> findWritingBlanks(const Page& page, const std::vector<Block>& blocks,
                                            const std::vector<DigitGrid>& grids) {
  return BlankFinder(page, blocks, grids).find();
}

}
