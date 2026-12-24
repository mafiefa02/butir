#include "leftovers.hpp"

#include "columns.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace butir::scanner {

namespace {

// How much the distance between options may differ from the blocks that were found.
constexpr double kStepTolerance = 0.25;
// How tall the other letters of a word can be, in marks. The walls of a table cell are taller.
constexpr double kTextHeight = 0.5;
constexpr double kTallestText = 1.5;
// An option stands alone. This share of the paper between two options must be clear.
constexpr double kClearPaper = 0.6;
// Letters differ in width. This is relative to the usual one.
constexpr double kWidestLetter = 1.6;
// The share of a block's rows that must have a mark beside them to show a lost column.
constexpr double kColumnShare = 0.25;
constexpr std::ptrdiff_t kRepeatedRows = 3;
// A second section can have other bubbles or wider steps, relative to the first.
constexpr double kSmallestOther = 0.6;
constexpr double kLargestOther = 2;
constexpr double kWidestOtherStep = 4;
constexpr double kSquareShape = 1.4;
constexpr double kSameSize = 0.15;
// The room that up to three digits take, in digit heights.
constexpr double kNumberWidth = 2;

struct PrintedMark {
  Rect box;
  // Bubbles that stand close together can blur into one mark, and then share its index.
  std::size_t source;
  // True if it may be a bubble that a student filled in, or a word of that size.
  bool filled;
  // True if it belongs to a block, as an option or as a question number.
  bool explained;
};

class LeftoverSearch {
 public:
  LeftoverSearch(const Page& page, const std::vector<Block>& blocks) : page_(page), blocks_(blocks) {
    std::vector<double> widths;
    std::vector<double> heights;
    std::ptrdiff_t bubbles = 0;
    for (const Mark& mark : page.marks) {
      if (!isOption(mark.box)) continue;
      widths.push_back(mark.box.width());
      heights.push_back(mark.box.height());
      if (mark.enclosesInk || isHollow(mark.box)) ++bubbles;
    }
    width_ = median(widths);
    height_ = median(heights);
    hasBubbles_ = bubbles * 2 > std::ssize(widths);
    const double clear = kClearPaper * (blocks_.front().optionStep - width_);
    for (std::size_t i = 0; i < page.marks.size(); ++i) {
      const Mark& mark = page.marks[i];
      if (!similar(mark.box.height(), height_)) continue;
      if (hasBubbles_) {
        addBubbles(mark, i);
      } else if (mark.box.width() < kWidestLetter * width_ && hasClearPaper(mark.box, clear)) {
        marks_.push_back({mark.box, i, false, isOption(mark.box) || isNumber(mark.box)});
      }
    }
  }

  // Finds a row of options that no block has.
  bool findsRow() const {
    const Block& model = blocks_.front();
    const std::size_t options = model.rows.front().cells.size();
    // Text never has bubbles, but it can have two lone letters.
    const std::size_t enough = hasBubbles_ ? 2 : std::max<std::size_t>(2, options - 1);
    std::vector<double> partialRows;
    for (const PrintedMark& start : marks_) {
      if (start.explained) continue;
      std::size_t count = 1;
      int filled = start.filled ? 1 : 0;
      const PrintedMark* last = &start;
      while (count < options) {
        // One option may be hidden under a pen mark.
        const PrintedMark* next = findRightOf(*last, 1);
        if (next == nullptr) next = findRightOf(*last, 2);
        if (next == nullptr || (next->filled && ++filled > 1)) break;
        last = next;
        ++count;
      }
      if (count >= enough && last->source != start.source) return true;
      if (count >= 2) partialRows.push_back(start.box.centerX());
    }
    // Part of a row can be a coincidence, but not on several rows under each other.
    return std::any_of(partialRows.begin(), partialRows.end(), [&](double x) {
      return std::count_if(partialRows.begin(), partialRows.end(), [&](double other) {
        return std::abs(other - x) < kStepTolerance * model.optionStep;
      }) >= kRepeatedRows;
    });
  }

  // Finds a column of bubbles without a second one beside it, as where the photo ends.
  bool findsLoneColumn() const {
    if (!hasBubbles_) return false;
    return std::any_of(marks_.begin(), marks_.end(), [&](const PrintedMark& mark) {
      if (mark.explained || mark.filled) return false;
      return std::count_if(marks_.begin(), marks_.end(), [&](const PrintedMark& other) {
        return !other.explained && !other.filled &&
               std::abs(other.box.centerX() - mark.box.centerX()) < width_ * kAlignment / 2 &&
               std::abs(other.box.width() - mark.box.width()) < kSameSize * width_ &&
               std::abs(other.box.height() - mark.box.height()) < kSameSize * height_;
      }) > kRepeatedRows;
    });
  }

  // Finds rows of options that are printed in another way, such as true or false questions.
  bool findsSection() const {
    std::vector<Rect> others;
    for (const Mark& mark : page_.marks) {
      const Rect& box = mark.box;
      const double size = box.height() / height_;
      if (size < kSmallestOther || size > kLargestOther || isOption(box)) continue;
      const bool isFrame = (mark.enclosesInk || isHollow(box)) && box.width() < kSquareShape * box.height() &&
                           box.height() < kSquareShape * box.width();
      if (isFrame ? hasBubbles_ : hasClearPaper(box, box.height()) && !isNumber(box)) others.push_back(box);
    }
    struct Pair {
      double x;
      double step;
      double height;
    };
    std::vector<Pair> pairs;
    const double widestStep = kWidestOtherStep * blocks_.front().optionStep;
    for (const Rect& left : others) {
      double step = widestStep;
      for (const Rect& right : others) {
        const double distance = right.centerX() - left.centerX();
        if (distance > left.width() && distance < step && similar(left.height(), right.height()) &&
            std::abs(right.centerY() - left.centerY()) < height_ * kAlignment) {
          step = distance;
        }
      }
      if (step < widestStep) pairs.push_back({left.centerX(), step, left.height()});
    }
    return std::any_of(pairs.begin(), pairs.end(), [&](const Pair& pair) {
      return std::count_if(pairs.begin(), pairs.end(), [&](const Pair& other) {
        return std::abs(other.x - pair.x) < width_ * kAlignment &&
               std::abs(other.step - pair.step) < width_ * kAlignment &&
               std::abs(other.height - pair.height) < kSameSize * pair.height;
      }) >= kRepeatedRows;
    });
  }

  // Finds one more option on the rows of a block.
  bool findsColumn() const {
    return std::any_of(blocks_.begin(), blocks_.end(), [&](const Block& block) {
      const auto rowsWithMark = [&](bool right) {
        return std::count_if(block.rows.begin(), block.rows.end(), [&](const Row& row) {
          const Cell& edge = right ? row.cells.back() : row.cells.front();
          const double x = edge.center.x + (right ? block.optionStep : -block.optionStep);
          return std::any_of(marks_.begin(), marks_.end(), [&](const PrintedMark& mark) {
            return !mark.explained && !mark.filled &&
                   std::abs(mark.box.centerX() - x) < kStepTolerance * block.optionStep &&
                   std::abs(mark.box.centerY() - edge.center.y) < height_ * kAlignment;
          });
        });
      };
      const double enough = std::max(1.0, kColumnShare * static_cast<double>(block.rows.size()));
      return static_cast<double>(rowsWithMark(true)) > enough ||
             static_cast<double>(rowsWithMark(false)) > enough;
    });
  }

 private:
  bool isOption(const Rect& box) const {
    return std::any_of(blocks_.begin(), blocks_.end(), [&](const Block& block) {
      return std::any_of(block.rows.begin(), block.rows.end(), [&](const Row& row) {
        return std::any_of(row.cells.begin(), row.cells.end(), [&](const Cell& cell) {
          return std::abs(cell.center.x - box.centerX()) < block.boxWidth / 2 &&
                 std::abs(cell.center.y - box.centerY()) < block.boxHeight / 2;
        });
      });
    });
  }

  // Tells an empty bubble from a letter or a word.
  bool isHollow(const Rect& box) const {
    for (double y = box.top + box.height() * 0.3; y < box.bottom - box.height() * 0.3; ++y) {
      const std::uint8_t* row = page_.ink.row(static_cast<int>(y));
      for (double x = box.left + box.width() * 0.3; x < box.right - box.width() * 0.3; ++x) {
        if (row[static_cast<int>(x)] != 0) return false;
      }
    }
    return true;
  }

  void addBubbles(const Mark& mark, std::size_t source) {
    const Rect& box = mark.box;
    const double step = blocks_.front().optionStep;
    const int count = 1 + static_cast<int>(std::lround((box.width() - width_) / step));
    const double width = box.width() - (count - 1) * step;
    if (count < 1 || !similar(width, width_)) return;
    for (int i = 0; i < count; ++i) {
      const double left = box.left + i * step;
      const Rect bubble{left, box.top, left + width, box.bottom};
      const bool filled = !mark.enclosesInk && !isHollow(bubble);
      if (!filled || count == 1) marks_.push_back({bubble, source, filled, isOption(bubble)});
    }
  }

  bool isNumber(const Rect& box) const {
    return std::any_of(blocks_.begin(), blocks_.end(), [&](const Block& block) {
      return std::any_of(block.rows.begin(), block.rows.end(), [&](const Row& row) {
        const double numbersEnd = row.cells.front().center.x - block.numberGap;
        return std::abs(box.centerY() - row.y) < block.rowStep / 2 &&
               box.left > numbersEnd - kNumberWidth * block.textHeight &&
               box.right < numbersEnd + block.textHeight / 2;
      });
    });
  }

  const PrintedMark* findRightOf(const PrintedMark& from, int places) const {
    const double step = blocks_.front().optionStep;
    const auto found = std::find_if(marks_.begin(), marks_.end(), [&](const PrintedMark& to) {
      return !to.explained &&
             std::abs(to.box.centerX() - from.box.centerX() - places * step) <
                 kStepTolerance * step &&
             std::abs(to.box.centerY() - from.box.centerY()) < places * height_ * kAlignment;
    });
    return found == marks_.end() ? nullptr : &*found;
  }

  // Tells whether no other print of a text line is closer than `clear` on either side.
  bool hasClearPaper(const Rect& box, double clear) const {
    return std::none_of(page_.components.begin(), page_.components.end(), [&](const Component& other) {
      const double gap = std::max(other.box.left - box.right, box.left - other.box.right);
      return gap > -width_ / 4 && gap < clear && other.box.height() > kTextHeight * height_ &&
             other.box.height() < kTallestText * height_ &&
             other.box.centerY() > box.top && other.box.centerY() < box.bottom;
    });
  }

  const Page& page_;
  const std::vector<Block>& blocks_;
  // The usual size of an option on this sheet.
  double width_ = 0;
  double height_ = 0;
  bool hasBubbles_ = false;
  std::vector<PrintedMark> marks_;
};

}

bool hasLeftoverOptions(const Page& page, const std::vector<Block>& blocks) {
  const LeftoverSearch search{page, blocks};
  return search.findsRow() || search.findsColumn() || search.findsLoneColumn() ||
         search.findsSection();
}

}
