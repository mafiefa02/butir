#include "numbering.hpp"

#include "glyphs.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <optional>
#include <span>
#include <utility>

namespace butir::scanner {

namespace {

// Numbers beyond the last question, to notice a sheet whose start is missing.
constexpr int kExtraNumbers = 40;
constexpr int kHighestNumber = 250;
// The gap between two digits, relative to their height.
constexpr double kDigitGap = 0.6;
// The order must beat every other reading of a block by this much per row.
constexpr double kClearMargin = 0.05;
constexpr double kReadableShare = 0.5;
// Any number that matches this well was probably printed, and below the lower limit not.
constexpr double kReadableNumber = 0.5;
constexpr double kUnreadableNumber = 0.35;
constexpr double kEvenRowStep = 0.12;
// A single row contradicts the order if another number matches this much better.
constexpr double kContradiction = 0.12;
// A distance between rows that starts a new group, in row steps.
constexpr double kGroupGap = 1.25;
// This many numbers in a row after the last question are more questions.
constexpr int kMoreNumbers = 3;
// Dots beside a number that make it a line to write on.
constexpr std::ptrdiff_t kDottedLine = 8;

// The box around the printed number of a row.
std::optional<Rect> findNumber(const Page& page, const Block& block, const Row& row,
                               double leftLimit) {
  const double optionLeft = row.cells.front().center.x - block.boxWidth / 2;
  const double farthest =
      std::max(leftLimit, row.cells.front().center.x - kNumberReach * block.optionStep);
  std::vector<Rect> parts;
  for (const Component& component : page.components) {
    const Rect& box = component.box;
    if (box.centerX() < farthest || box.centerX() > optionLeft) continue;
    if (box.right > row.cells.front().center.x) continue;
    if (std::abs(box.centerY() - row.y) > block.boxHeight * 0.4) continue;
    if (box.height() < block.boxHeight * 0.22 || box.height() > block.boxHeight * 1.2) continue;
    if (box.width() > box.height() * 3) continue;
    parts.push_back(box);
  }
  if (parts.empty()) return std::nullopt;
  double tallest = 0;
  for (const Rect& part : parts) tallest = std::max(tallest, part.height());
  std::erase_if(parts, [&](const Rect& part) { return part.height() < tallest * 0.6; });
  std::sort(parts.begin(), parts.end(),
            [](const Rect& a, const Rect& b) { return a.right > b.right; });
  Rect number = parts.front();
  for (const Rect& part : parts) {
    if (number.left - part.right > kDigitGap * number.height()) break;
    number.left = std::min(number.left, part.left);
    number.top = std::min(number.top, part.top);
    number.bottom = std::max(number.bottom, part.bottom);
  }
  if (number.width() > number.height() * 3) return std::nullopt;
  return number;
}

// A narrow table cell can break a number of two digits into two lines, one above the middle
// of the row and one below.
std::optional<std::pair<Rect, Rect>> findStackedDigits(const Page& page, const Block& block,
                                                       const Row& row, double leftLimit) {
  const double optionX = row.cells.front().center.x;
  const double farthest = std::max(leftLimit, optionX - kNumberReach * block.optionStep);
  const Rect* above = nullptr;
  const Rect* below = nullptr;
  for (const Component& component : page.components) {
    const Rect& box = component.box;
    if (box.centerX() < farthest || box.right > optionX - block.boxWidth / 2) continue;
    if (std::abs(box.centerY() - row.y) > block.rowStep / 2) continue;
    if (box.height() < block.boxHeight * 0.35 || box.height() > block.boxHeight) continue;
    if (box.width() > box.height()) continue;
    const Rect*& place = box.centerY() < row.y ? above : below;
    if (place != nullptr) return std::nullopt;
    place = &box;
  }
  if (above == nullptr || below == nullptr) return std::nullopt;
  if (std::abs(above->centerX() - below->centerX()) > above->height() / 2) return std::nullopt;
  return std::pair{*above, *below};
}

// matches[n] tells how well a printed number looks like n. Empty if none was found.
using Matches = std::vector<double>;

std::vector<std::vector<Matches>> readNumbers(const Page& page, const std::vector<Block>& blocks,
                                              const NumberShapes& shapes) {
  std::vector<std::vector<Matches>> result;
  for (const Block& block : blocks) {
    double leftLimit = 0;
    for (const Block& other : blocks) {
      const Point end = other.rows.front().cells.back().center;
      const bool isBeside = other.rows.front().y < block.rows.back().y + block.rowStep &&
                            other.rows.back().y > block.rows.front().y - block.rowStep;
      if (isBeside && end.x < block.rows.front().cells.front().center.x) {
        leftLimit = std::max(leftLimit, end.x + other.boxWidth / 2);
      }
    }
    std::vector<Matches> rows;
    for (const Row& row : block.rows) {
      Matches matches;
      if (const std::optional<Rect> box = findNumber(page, block, row, leftLimit)) {
        const NumberPatch patch = readNumber(page.darkness, *box);
        for (int n = 0; n <= shapes.highest(); ++n) matches.push_back(shapes.match(patch, n));
      } else if (const auto digits = findStackedDigits(page, block, row, leftLimit)) {
        const GlyphPatch tens = readGlyph(page.darkness, digits->first);
        const GlyphPatch ones = readGlyph(page.darkness, digits->second);
        for (int n = 0; n <= shapes.highest(); ++n) {
          const double match = (matchGlyph(tens, static_cast<char>('0' + n / 10 % 10)) +
                                matchGlyph(ones, static_cast<char>('0' + n % 10))) / 2;
          matches.push_back(n < 10 || n > 99 ? -1 : match);
        }
      }
      rows.push_back(std::move(matches));
    }
    result.push_back(std::move(rows));
  }
  return result;
}

// One number per row of every block.
using Numbers = std::vector<std::vector<int>>;

struct Place {
  std::size_t block;
  std::size_t row;
  // Counts the larger gaps between the rows above this one.
  std::size_t group;
};

double leftOf(const Block& block) { return block.rows.front().cells.front().center.x; }

// The rows of blocks that stand under each other, for every such stack from left to right.
std::vector<std::vector<Place>> stackRows(const std::vector<Block>& blocks) {
  std::vector<std::size_t> order(blocks.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  std::sort(order.begin(), order.end(),
            [&](std::size_t a, std::size_t b) { return leftOf(blocks[a]) < leftOf(blocks[b]); });
  std::vector<std::vector<std::size_t>> stacks;
  for (const std::size_t block : order) {
    if (!stacks.empty() && leftOf(blocks[block]) - leftOf(blocks[stacks.back().front()]) <
                               blocks[block].optionStep) {
      stacks.back().push_back(block);
    } else {
      stacks.push_back({block});
    }
  }
  std::vector<std::vector<Place>> result;
  for (std::vector<std::size_t>& stack : stacks) {
    std::sort(stack.begin(), stack.end(), [&](std::size_t a, std::size_t b) {
      return blocks[a].rows.front().y < blocks[b].rows.front().y;
    });
    std::vector<Place> places;
    double lastY = 0;
    for (const std::size_t block : stack) {
      for (std::size_t row = 0; row < blocks[block].rows.size(); ++row) {
        const double y = blocks[block].rows[row].y;
        std::size_t group = places.empty() ? 0 : places.back().group;
        if (!places.empty() && y - lastY > kGroupGap * blocks[block].rowStep) ++group;
        places.push_back({block, row, group});
        lastY = y;
      }
    }
    result.push_back(std::move(places));
  }
  return result;
}

enum class Order { kDown, kAcross, kGroupByGroup };

Numbers numberInOrder(const std::vector<Block>& blocks, Order order) {
  Numbers numbers;
  for (const Block& block : blocks) numbers.emplace_back(block.rows.size(), 0);
  const std::vector<std::vector<Place>> stacks = stackRows(blocks);
  if (order == Order::kAcross) {
    for (std::size_t s = 0; s < stacks.size(); ++s) {
      for (std::size_t i = 0; i < stacks[s].size(); ++i) {
        numbers[stacks[s][i].block][stacks[s][i].row] = static_cast<int>(i * stacks.size() + s) + 1;
      }
    }
    return numbers;
  }
  std::size_t groups = 1;
  if (order == Order::kGroupByGroup) {
    for (const auto& stack : stacks) groups = std::max(groups, stack.back().group + 1);
  }
  int next = 1;
  for (std::size_t group = 0; group < groups; ++group) {
    for (const auto& stack : stacks) {
      for (const Place& place : stack) {
        if (groups > 1 && place.group != group) continue;
        numbers[place.block][place.row] = next++;
      }
    }
  }
  return numbers;
}

struct Fit {
  double match = -1;
  // The smallest lead over the same block with other numbers, per row.
  double margin = -1;
  // The share of rows with a printed number, in the block with the fewest.
  double readable = 0;
  // Rows whose printed number clearly looks like another number.
  int contradictions = 0;
};

// True if the printed number clearly is another one.
bool contradicts(const Matches& match, int number) {
  const double best = *std::max_element(match.begin() + 1, match.end());
  return best >= kReadableNumber && best - match[static_cast<std::size_t>(number)] > kContradiction;
}

Fit judge(const Numbers& numbers, const std::vector<std::vector<Matches>>& matches) {
  Fit fit;
  fit.margin = 1;
  fit.readable = 1;
  double sum = 0;
  int read = 0;
  for (std::size_t block = 0; block < numbers.size(); ++block) {
    // Every block is compared with itself under all other starting numbers.
    std::vector<double> totals;
    int first = 0;
    int readHere = 0;
    for (std::size_t row = 0; row < numbers[block].size(); ++row) {
      const Matches& match = matches[block][row];
      if (match.empty()) continue;
      const int number = numbers[block][row];
      if (number >= std::ssize(match)) return {};
      if (totals.empty()) {
        first = number;
        totals.assign(match.size(), 0);
      }
      ++read;
      ++readHere;
      const double here = match[static_cast<std::size_t>(number)];
      sum += here;
      if (contradicts(match, number)) {
        // Smudges and misprints stand alone between rows that agree.
        const auto agrees = [&](std::size_t other) {
          return other < numbers[block].size() && !matches[block][other].empty() &&
                 !contradicts(matches[block][other], numbers[block][other]);
        };
        if (!agrees(row - 1) || !agrees(row + 1)) ++fit.contradictions;
      }
      for (int start = 1; start < std::ssize(totals); ++start) {
        const int other = number - first + start;
        totals[static_cast<std::size_t>(start)] +=
            other < std::ssize(match) ? match[static_cast<std::size_t>(other)] : -1;
      }
    }
    fit.readable = std::min(fit.readable, static_cast<double>(readHere) /
                                              static_cast<double>(numbers[block].size()));
    if (totals.empty()) continue;
    for (int start = 1; start < std::ssize(totals); ++start) {
      if (start == first) continue;
      const double lead = totals[static_cast<std::size_t>(first)] - totals[static_cast<std::size_t>(start)];
      fit.margin = std::min(fit.margin, lead / readHere);
    }
  }
  if (read == 0) return {};
  fit.match = sum / read;
  return fit;
}

double bestMatch(const Matches& matches) {
  return matches.empty() ? 0 : *std::max_element(matches.begin() + 1, matches.end());
}

// The rows of a block read as consecutive numbers, or as every second, third or so on number.
struct Series {
  int start = 0;
  int step = 1;
  double match = 0;
};

Series bestSeries(std::span<const Matches> rows, int blocks) {
  Series best;
  std::size_t highest = 0;
  for (const Matches& row : rows) highest = std::max(highest, row.size());
  for (const int step : {1, blocks}) {
    for (int start = 1; start < static_cast<int>(highest); ++start) {
      double sum = 0;
      for (std::size_t row = 0; row < rows.size(); ++row) {
        const int number = start + static_cast<int>(row) * step;
        if (number < std::ssize(rows[row])) sum += rows[row][static_cast<std::size_t>(number)];
      }
      const double match = sum / static_cast<double>(rows.size());
      if (match > best.match) best = {start, step, match};
    }
  }
  return best;
}

// True if the first row cannot be the one before the others, such as a heading.
bool startsWithHeading(std::span<const Matches> rows, int blocks) {
  if (rows.size() < 4 || rows.front().empty()) return false;
  const Series others = bestSeries(rows.subspan(1), blocks);
  if (others.match < kReadableNumber) return false;
  const int expected = others.start - others.step;
  return expected < 1 || contradicts(rows.front(), expected);
}

// Text can pass for rows or small blocks, but it has no question numbers beside it.
void dropText(std::vector<Block>& blocks, std::vector<std::vector<Matches>>& matches) {
  int rows = 0;
  int numbered = 0;
  for (const std::vector<Matches>& block : matches) {
    for (const Matches& row : block) {
      ++rows;
      if (bestMatch(row) >= kReadableNumber) ++numbered;
    }
  }
  if (numbered < kReadableShare * rows) return;
  // A missing row at the start of a block shifts the numbers after it, which shows. One at
  // the end does not show, so there only an uneven step proves that it is text.
  const auto count = static_cast<int>(blocks.size());
  for (std::size_t b = 0; b < blocks.size(); ++b) {
    std::vector<Row>& block = blocks[b].rows;
    const auto lacksNumber = [&](std::size_t row) {
      return bestMatch(matches[b][row]) < kUnreadableNumber;
    };
    while (block.size() > 1 && (lacksNumber(0) || startsWithHeading(matches[b], count))) {
      block.erase(block.begin());
      matches[b].erase(matches[b].begin());
    }
    while (block.size() > 1 && lacksNumber(block.size() - 1) &&
           std::abs((block.back().y - block[block.size() - 2].y) / blocks[b].rowStep - 1) >
               kEvenRowStep) {
      block.pop_back();
      matches[b].pop_back();
    }
  }
  // The first block is the one that was read best.
  const std::size_t options = blocks.front().rows.front().cells.size();
  for (std::size_t b = blocks.size(); b-- > 0;) {
    if (blocks[b].rows.front().cells.size() == options && blocks[b].rows.size() > 2) continue;
    if (bestSeries(matches[b], count).match >= kReadableNumber) continue;
    blocks.erase(blocks.begin() + static_cast<std::ptrdiff_t>(b));
    matches.erase(matches.begin() + static_cast<std::ptrdiff_t>(b));
  }
}

// True if a dotted or solid line stands right of a number, as for a written answer.
bool isWritingLine(const Page& page, const Block& block, double fromX, double y) {
  const double text = block.textHeight;
  const auto isBeside = [&](const Rect& box) {
    return box.left > fromX && std::abs(box.centerY() - y) < text;
  };
  const auto dots = std::count_if(page.components.begin(), page.components.end(), [&](const Component& component) {
    return isBeside(component.box) && component.box.height() < text * 0.4;
  });
  if (dots >= kDottedLine) return true;
  const int top = std::max(0, static_cast<int>(y - text));
  const int bottom = std::min(page.rules.horizontal.height, static_cast<int>(y + text));
  const int left = std::max(0, static_cast<int>(fromX));
  const int right = std::min(page.rules.horizontal.width, static_cast<int>(fromX + 10 * text));
  for (int row = top; row < bottom; ++row) {
    int solid = 0;
    for (int x = left; x < right; ++x) solid += page.rules.horizontal.at(x, row) != 0 ? 1 : 0;
    if (solid * 2 > right - left) return true;
  }
  return false;
}

bool numbersGoOn(const Page& page, const std::vector<Block>& blocks, const NumberShapes& shapes, int last) {
  return std::any_of(blocks.begin(), blocks.end(), [&](const Block& block) {
    if (block.numberGap == 0) return false;
    const Row& lowest = block.rows.back();
    const double numbersEnd = lowest.cells.front().center.x - block.numberGap;
    std::vector<double> heights;
    for (const Component& component : page.components) {
      const Rect& box = component.box;
      if (box.centerY() > lowest.y + block.rowStep / 2 && similar(box.height(), block.textHeight) &&
          std::abs(box.centerX() - numbersEnd) < 2 * block.textHeight) {
        heights.push_back(box.centerY());
      }
    }
    std::sort(heights.begin(), heights.end());
    int next = last + 1;
    for (const double y : heights) {
      Row row{y, lowest.cells};
      const std::optional<Rect> box = findNumber(page, block, row, 0);
      if (!box || next > shapes.highest()) continue;
      const NumberPatch patch = readNumber(page.darkness, *box);
      Matches matches;
      for (int n = 0; n <= shapes.highest(); ++n) matches.push_back(shapes.match(patch, n));
      if (matches[static_cast<std::size_t>(next)] < kReadableNumber || contradicts(matches, next)) continue;
      if (isWritingLine(page, block, box->right, y)) continue;
      if (++next > last + kMoreNumbers) return true;
    }
    return false;
  });
}

}

Numbering numberRows(const Page& page, std::vector<Block>& blocks) {
  Numbering result;
  int candidates = 0;
  for (const Block& block : blocks) candidates += static_cast<int>(block.rows.size());
  if (candidates == 0 || candidates > kHighestNumber) return result;
  const NumberShapes shapes{candidates + kExtraNumbers};
  auto matches = readNumbers(page, blocks, shapes);
  dropText(blocks, matches);
  if (blocks.empty()) return result;
  Fit bestFit;
  for (const Order order : {Order::kDown, Order::kAcross, Order::kGroupByGroup}) {
    Numbers numbers = numberInOrder(blocks, order);
    const Fit fit = judge(numbers, matches);
    if (order != Order::kDown && fit.match <= bestFit.match) continue;
    result.numbers = std::move(numbers);
    bestFit = fit;
  }
  int rows = 0;
  int numbered = 0;
  for (const std::vector<Matches>& block : matches) {
    rows += static_cast<int>(block.size());
    numbered += static_cast<int>(std::count_if(block.begin(), block.end(), [](const Matches& row) {
      return bestMatch(row) >= kReadableNumber;
    }));
  }
  result.numberedShare = static_cast<double>(numbered) / rows;
  result.goesOn = numbersGoOn(page, blocks, shapes, rows);
  // A spare row at the end of a block has options but no number.
  const bool endsNumbered = std::none_of(matches.begin(), matches.end(), [](const std::vector<Matches>& block) {
    return block.empty() || block.back().empty();
  });
  result.confirmed = endsNumbered && bestFit.margin >= kClearMargin && bestFit.readable >= kReadableShare &&
                     bestFit.contradictions == 0;
  return result;
}

}
