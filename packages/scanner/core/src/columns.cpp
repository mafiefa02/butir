#include "columns.hpp"

#include "image.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <utility>

namespace butir::scanner {

namespace {

constexpr double kSharedRows = 0.6;
// A shape that matches a digit this much better than a letter is not that letter.
constexpr double kDigitLead = 0.1;
// Two stacks of marks in line hold the same letter if they look at least this alike.
constexpr double kSameLook = 0.7;

// Positions inside a mark: 0 is the middle and 1 is on the frame.
enum class FrameShape { kCircle, kSquare };

double framePosition(FrameShape shape, double dx, double dy) {
  return shape == FrameShape::kCircle ? std::hypot(dx, dy) : std::max(std::abs(dx), std::abs(dy));
}

struct Inside {
  FrameShape shape;
  double width;
  double height;
  double limit;

  bool contains(const Raster<std::uint8_t>& look, int x, int y) const {
    return framePosition(shape, (x + 0.5 - look.width / 2.0) * 2 / width,
                         (y + 0.5 - look.height / 2.0) * 2 / height) <= limit;
  }
};

// The area inside a frame, up to the clear gap between the frame and the letter.
Inside insideFrame(const Raster<std::uint8_t>& look, FrameShape shape, double width,
                   double height) {
  constexpr std::size_t kRings = 20;
  constexpr std::size_t kInnermostFrame = 13;
  constexpr std::size_t kInnermostGap = 9;
  constexpr double kFrameShare = 0.6;
  // A ring this much lighter than the frame is clear paper.
  constexpr double kClearShare = 0.12;
  std::array<double, kRings> means{};
  constexpr int kPoints = 64;
  for (int point = 0; point < kPoints; ++point) {
    const double angle = 2 * std::numbers::pi * (point + 0.5) / kPoints;
    const double onFrame = 1 / framePosition(shape, std::cos(angle), std::sin(angle));
    const double toFrameX = std::cos(angle) * onFrame * width / 2;
    const double toFrameY = std::sin(angle) * onFrame * height / 2;
    for (std::size_t ring = 0; ring < kRings; ++ring) {
      const double reach = (static_cast<double>(ring) + 0.5) / static_cast<double>(kRings);
      means[ring] += sample(look, look.width / 2.0 + toFrameX * reach,
                            look.height / 2.0 + toFrameY * reach) / kPoints;
    }
  }
  // The frame is the outermost dark ring. A letter can be darker, but lies further in.
  const double dark =
      kFrameShare * *std::max_element(means.begin() + kInnermostFrame, means.end());
  std::size_t frame = means.size() - 1;
  while (frame > kInnermostFrame && (means[frame] < dark || means[frame] < means[frame - 1])) {
    --frame;
  }
  std::size_t gap = frame;
  while (gap > kInnermostGap && means[gap] > kClearShare * means[frame] &&
         means[gap - 1] < means[gap]) {
    --gap;
  }
  return {shape, width, height, (static_cast<double>(gap) + 0.5) / static_cast<double>(kRings)};
}

// The tight box around the ink in a part of the image.
std::optional<Rect> inkInside(const Raster<std::uint8_t>& look, const Inside& area,
                              double threshold, double share) {
  int darkest = 0;
  int brightest = 255;
  for (int y = 0; y < look.height; ++y) {
    for (int x = 0; x < look.width; ++x) {
      if (!area.contains(look, x, y)) continue;
      darkest = std::max<int>(darkest, look.at(x, y));
      brightest = std::min<int>(brightest, look.at(x, y));
    }
  }
  if (darkest < threshold) return std::nullopt;
  Rect box{static_cast<double>(look.width), static_cast<double>(look.height), 0, 0};
  for (int y = 0; y < look.height; ++y) {
    for (int x = 0; x < look.width; ++x) {
      if (!area.contains(look, x, y) || look.at(x, y) < brightest + share * (darkest - brightest)) continue;
      box.left = std::min<double>(box.left, x);
      box.right = std::max<double>(box.right, x + 1);
      box.top = std::min<double>(box.top, y);
      box.bottom = std::max<double>(box.bottom, y + 1);
    }
  }
  return box;
}

LetterMatches matchLetters(const GlyphPatch& shape) {
  LetterMatches matches{};
  for (std::size_t i = 0; i < matches.size(); ++i) {
    matches[i] = matchGlyph(shape, static_cast<char>('A' + i));
  }
  double digit = 0;
  for (char character = '0'; character <= '9'; ++character) {
    digit = std::max(digit, matchGlyph(shape, character));
  }
  // The numbers 10 to 19 of the next block share a digit, so they can look like a letter.
  for (double& match : matches) {
    if (digit > match + kDigitLead) match = 0;
  }
  return matches;
}

// Blur makes parts of a letter fainter than others, so its box is not certain. Each share
// of the darkest ink gives one box to try.
constexpr std::array kInkShares{0.5, 0.35, 0.25};

// `areas` are different guesses of where the letter is. If any of them is clear, there is none.
std::optional<Reading> readRepeated(const Page& page, const Column& column,
                                    const std::vector<Inside>& areas) {
  std::optional<Reading> reading;
  double bestMatch = -1;
  Rect bestBox;
  std::vector<Rect> tried;
  for (const Inside& area : areas) {
    for (const double share : kInkShares) {
      const std::optional<Rect> box = inkInside(column.look, area, page.threshold, share);
      if (!box) return std::nullopt;
      if (std::find(tried.begin(), tried.end(), *box) != tried.end()) continue;
      tried.push_back(*box);
      if (!reading) {
        reading.emplace();
        reading->matches.fill(-1);
      }
      const GlyphPatch shape = readGlyph(column.look, *box);
      const LetterMatches matches = matchLetters(shape);
      for (std::size_t i = 0; i < matches.size(); ++i) {
        reading->matches[i] = std::max(reading->matches[i], matches[i]);
        if (matches[i] <= bestMatch) continue;
        bestMatch = matches[i];
        bestBox = *box;
        reading->shape = shape;
      }
    }
  }
  if (!reading) return std::nullopt;
  std::vector<double> likeness;
  for (const Point& mark : column.marks) {
    const double left = mark.x - column.look.width / 2.0;
    const double top = mark.y - column.look.height / 2.0;
    const GlyphPatch shape = readGlyph(page.darkness, {bestBox.left + left, bestBox.top + top,
                                                       bestBox.right + left, bestBox.bottom + top});
    likeness.push_back(correlate(shape, reading->shape));
  }
  reading->sameness = median(likeness);
  return reading;
}

// Reads the letter that is printed once above a column of empty bubbles.
std::optional<Reading> readHeader(const Page& page, const Column& column) {
  const Point top = column.marks.front();
  double reach = column.size() * 3;
  if (column.marks.size() > 1) reach = std::max(reach, 1.5 * (column.marks[1].y - top.y));
  const Component* nearest = nullptr;
  for (const Component& component : page.components) {
    const Rect& box = component.box;
    if (std::abs(box.centerX() - top.x) > column.size() * kAlignment) continue;
    if (box.centerY() > top.y - column.size() * 0.6 || box.centerY() < top.y - reach) continue;
    if (box.height() < column.size() * 0.3 || box.height() > column.size() * 1.2) continue;
    if (nearest == nullptr || box.centerY() > nearest->box.centerY()) nearest = &component;
  }
  if (nearest == nullptr) return std::nullopt;
  Reading reading;
  reading.shape = readGlyph(page.darkness, nearest->box);
  reading.matches = matchLetters(reading.shape);
  reading.sameness = 1;
  return reading;
}

// The letter above a column of bubbles can pass for one more mark, but it is smaller.
void dropHeader(const Page& page, std::vector<int>& stack) {
  constexpr double kHeaderSize = 0.85;
  const auto markAt = [&](std::size_t i) -> const Mark& {
    return page.marks[static_cast<std::size_t>(stack[i])];
  };
  std::sort(stack.begin(), stack.end(), [&](int a, int b) {
    return page.marks[static_cast<std::size_t>(a)].box.top <
           page.marks[static_cast<std::size_t>(b)].box.top;
  });
  std::vector<double> sizes;
  for (std::size_t i = 0; i < stack.size(); ++i) sizes.push_back(markAt(i).size());
  if (stack.size() > 2 && markAt(0).size() < kHeaderSize * median(sizes)) stack.erase(stack.begin());
}

}

// Pen marks differ per row, so a low percentile over the rows removes them.
Raster<std::uint8_t> typicalLook(const Page& page, const std::vector<Point>& centers, int width,
                                 int height) {
  constexpr double kPercentile = 0.4;
  Raster<std::uint8_t> look(width, height);
  std::vector<std::uint8_t> values(centers.size());
  const auto pick = static_cast<std::ptrdiff_t>(static_cast<double>(values.size() - 1) * kPercentile);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      for (std::size_t i = 0; i < centers.size(); ++i) {
        values[i] = static_cast<std::uint8_t>(sample(page.darkness, centers[i].x + x + 0.5 - width / 2.0,
                                                     centers[i].y + y + 0.5 - height / 2.0));
      }
      std::nth_element(values.begin(), values.begin() + pick, values.end());
      look.at(x, y) = values[static_cast<std::size_t>(pick)];
    }
  }
  return look;
}

void readColumn(const Page& page, Column& column) {
  const int side = static_cast<int>(std::ceil(column.size() * 1.3)) + 2;
  column.look = typicalLook(page, column.marks, side, side);
  column.plain =
      readRepeated(page, column, {{FrameShape::kSquare, column.size() + 2, column.size() + 2, 1}});
  column.framed = readRepeated(
      page, column,
      {insideFrame(column.look, FrameShape::kCircle, column.width, column.height),
       insideFrame(column.look, FrameShape::kSquare, column.width, column.height)});
  if (!column.framed) column.header = readHeader(page, column);
}

GlyphPatch readMark(const Page& page, const Mark& mark) {
  const int width = static_cast<int>(std::ceil(mark.box.width()));
  const int height = static_cast<int>(std::ceil(mark.box.height()));
  const Raster<std::uint8_t> look =
      typicalLook(page, {{mark.box.centerX(), mark.box.centerY()}}, width, height);
  const Inside inside = insideFrame(look, FrameShape::kCircle, width, height);
  if (const auto box = inkInside(look, inside, page.threshold, 0.5)) {
    return readGlyph(look, *box);
  }
  return {};
}

std::vector<Column> findColumns(const Page& page) {
  std::vector<int> parents(page.marks.size());
  std::iota(parents.begin(), parents.end(), 0);
  const auto root = [&](int i) {
    while (parents[static_cast<std::size_t>(i)] != i) i = parents[static_cast<std::size_t>(i)];
    return i;
  };
  std::vector<bool> used(page.marks.size(), false);
  for (const Lattice& lattice : page.lattices) {
    for (const Tile& tile : lattice.tiles) {
      for (const auto& [above, below] : {std::pair{tile.topLeft, tile.bottomLeft},
                                         std::pair{tile.topRight, tile.bottomRight}}) {
        used[static_cast<std::size_t>(above)] = used[static_cast<std::size_t>(below)] = true;
        parents[static_cast<std::size_t>(root(below))] = root(above);
      }
    }
  }
  struct Stack {
    std::vector<int> marks;
    double x;
    double size;
    GlyphPatch look;
  };
  std::vector<Stack> stacks;
  std::vector<int> stackOf(page.marks.size(), -1);
  for (std::size_t i = 0; i < page.marks.size(); ++i) {
    if (!used[i]) continue;
    int& index = stackOf[static_cast<std::size_t>(root(static_cast<int>(i)))];
    if (index < 0) {
      index = static_cast<int>(stacks.size());
      stacks.push_back({});
    }
    stacks[static_cast<std::size_t>(index)].marks.push_back(static_cast<int>(i));
  }
  for (Stack& stack : stacks) {
    std::vector<double> xs;
    std::vector<double> sizes;
    for (const int mark : stack.marks) {
      xs.push_back(page.marks[static_cast<std::size_t>(mark)].box.centerX());
      sizes.push_back(page.marks[static_cast<std::size_t>(mark)].size());
    }
    stack.x = median(xs);
    stack.size = median(sizes);
    std::vector<Point> centers;
    for (const int mark : stack.marks) {
      const Rect& box = page.marks[static_cast<std::size_t>(mark)].box;
      centers.push_back({box.centerX(), box.centerY()});
    }
    const int side = static_cast<int>(std::ceil(stack.size)) + 2;
    stack.look = readGlyph(typicalLook(page, centers, side, side),
                           {0, 0, static_cast<double>(side), static_cast<double>(side)});
  }
  std::stable_sort(stacks.begin(), stacks.end(), [](const Stack& a, const Stack& b) {
    return a.marks.size() > b.marks.size();
  });

  std::vector<Column> columns;
  std::vector<bool> merged(stacks.size(), false);
  for (std::size_t i = 0; i < stacks.size(); ++i) {
    if (merged[i]) continue;
    std::vector<int> members = stacks[i].marks;
    for (std::size_t j = i + 1; j < stacks.size(); ++j) {
      if (merged[j] || !similar(stacks[j].size, stacks[i].size)) continue;
      if (std::abs(stacks[j].x - stacks[i].x) > kAlignment * stacks[i].size) continue;
      if (correlate(stacks[i].look, stacks[j].look) < kSameLook) continue;
      merged[j] = true;
      members.insert(members.end(), stacks[j].marks.begin(), stacks[j].marks.end());
    }
    dropHeader(page, members);
    Column column;
    std::vector<double> xs;
    std::vector<double> widths;
    std::vector<double> heights;
    for (const int member : members) {
      const Rect& box = page.marks[static_cast<std::size_t>(member)].box;
      column.marks.push_back({box.centerX(), box.centerY()});
      xs.push_back(box.centerX());
      widths.push_back(box.width());
      heights.push_back(box.height());
    }
    std::sort(column.marks.begin(), column.marks.end(),
              [](Point a, Point b) { return a.y < b.y; });
    column.x = median(xs);
    column.width = median(widths);
    column.height = median(heights);
    columns.push_back(std::move(column));
  }
  std::sort(columns.begin(), columns.end(),
            [](const Column& a, const Column& b) { return a.x < b.x; });
  return columns;
}

bool shareRows(const Column& a, const Column& b) {
  if (!similar(a.size(), b.size())) return false;
  const double tolerance = kAlignment * std::max(a.size(), b.size());
  std::size_t shared = 0;
  std::size_t j = 0;
  for (const Point& mark : a.marks) {
    while (j < b.marks.size() && b.marks[j].y < mark.y - tolerance) ++j;
    if (j < b.marks.size() && b.marks[j].y <= mark.y + tolerance) ++shared;
  }
  return static_cast<double>(shared) >=
         kSharedRows * static_cast<double>(std::min(a.marks.size(), b.marks.size()));
}

}
