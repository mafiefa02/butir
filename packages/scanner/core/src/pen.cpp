#include "pen.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <numbers>
#include <utility>

namespace butir::scanner {

namespace {

// Each option is redrawn with this many pixels across its box, and this many around it.
constexpr int kBoxPixels = 32;
constexpr int kAround = 24;
constexpr int kSide = kBoxPixels + 2 * kAround;
constexpr std::size_t kMostSamples = 25;
// Up to 7 in 10 options may be marked and still show what is printed under the marks.
constexpr double kCleanShare = 0.3;
constexpr std::ptrdiff_t kFewestRows = 5;
// Less than this share of the places may be empty paper and still show the print.
constexpr double kUsualShare = 0.4;
// The part of the box that belongs to the middle, as a radius in box widths.
constexpr double kMiddle = 0.4;
// The faintest pen mark, compared with solid print.
constexpr double kFaintestPen = 0.12;

double distanceFromMiddle(int x, int y) {
  return std::hypot(x + 0.5 - kSide / 2.0, y + 0.5 - kSide / 2.0) / kBoxPixels;
}

// The ink at one pixel of the redrawn option.
double inkAt(const InkImage& ink, const Box& box, int x, int y) {
  const auto& c = box.corners;
  const double down = (y + 0.5 - kAround) / kBoxPixels;
  const double across = (x + 0.5 - kAround) / kBoxPixels;
  const auto mix = [&](double Point::* axis) {
    return (c[0].*axis * (1 - across) + c[1].*axis * across) * (1 - down) +
           (c[3].*axis * (1 - across) + c[2].*axis * across) * down;
  };
  return sample(ink.darkness, mix(&Point::x), mix(&Point::y));
}

Raster<std::uint8_t> redraw(const InkImage& ink, const Box& box) {
  Raster<std::uint8_t> patch(kSide, kSide);
  for (int y = 0; y < kSide; ++y) {
    for (int x = 0; x < kSide; ++x) patch.at(x, y) = static_cast<std::uint8_t>(inkAt(ink, box, x, y) + 0.5);
  }
  return patch;
}

// The darkness that this share of the patches stays below, for each pixel. Pen marks are not
// in it if they are on fewer of the patches.
Raster<std::uint8_t> sharedPrint(const std::vector<const Raster<std::uint8_t>*>& patches, double share) {
  std::vector<const Raster<std::uint8_t>*> chosen;
  const std::size_t count = std::min(kMostSamples, patches.size());
  for (std::size_t i = 0; i < count; ++i) chosen.push_back(patches[i * patches.size() / count]);
  Raster<std::uint8_t> print(kSide, kSide);
  std::array<std::uint8_t, kMostSamples> values{};
  const auto rank = static_cast<std::ptrdiff_t>(static_cast<double>(count - 1) * share);
  for (std::size_t i = 0; i < print.pixels.size(); ++i) {
    for (std::size_t k = 0; k < count; ++k) values[k] = chosen[k]->pixels[i];
    std::nth_element(values.begin(), values.begin() + rank, values.begin() + static_cast<std::ptrdiff_t>(count));
    print.pixels[i] = values[static_cast<std::size_t>(rank)];
  }
  return print;
}

// Makes the print one pixel wider, so that a small error in its place leaves no edges.
Raster<std::uint8_t> widen(const Raster<std::uint8_t>& print) {
  Raster<std::uint8_t> result(kSide, kSide);
  for (int y = 0; y < kSide; ++y) {
    for (int x = 0; x < kSide; ++x) {
      std::uint8_t most = 0;
      for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
          most = std::max(most, print.at(std::clamp(x + dx, 0, kSide - 1), std::clamp(y + dy, 0, kSide - 1)));
        }
      }
      result.at(x, y) = most;
    }
  }
  return result;
}

// How alike the print and the ink at a place are, from -1 to 1. Looks at every `skip` pixels.
template <typename InkAt>
double correlatePrint(const Raster<std::uint8_t>& print, int skip, InkAt inkAt) {
  double count = 0;
  double sumA = 0;
  double sumB = 0;
  double sumAA = 0;
  double sumBB = 0;
  double sumAB = 0;
  for (int y = kAround; y < kSide - kAround; y += skip) {
    for (int x = kAround; x < kSide - kAround; x += skip) {
      const double a = inkAt(x, y);
      const double b = print.at(x, y);
      ++count;
      sumA += a;
      sumB += b;
      sumAA += a * a;
      sumBB += b * b;
      sumAB += a * b;
    }
  }
  const double spread = (sumAA - sumA * sumA / count) * (sumBB - sumB * sumB / count);
  return spread <= 0 ? 0 : (sumAB - sumA * sumB / count) / std::sqrt(spread);
}

// Steps of the search for a stroke across print, which hides it.
constexpr int kHiddenGap = 6;
// How far from the middle of a place the middle of its own mark can be, in box widths.
constexpr double kCentered = 0.42;
// A stroke counts as another place's only if it is closer to it than this.
constexpr double kSurelyCentered = 0.3;
constexpr double kSmallestStroke = 0.4;
constexpr double kLargestStroke = 3;
// Larger ones are often two marks that touch.
constexpr double kLargestSingle = 2.3;
// A mark has at least this share of the ink of the mark that it touches.
constexpr double kLeastOfPair = 0.65;
// How far apart two places can be that one mark crosses.
constexpr double kStrokeReach = 3.2;
// Even a short slash is longer than this. What is smaller is a piece of a mark.
constexpr double kSmallestMark = 0.6;
// Beyond this a stroke is not meant for the place.
constexpr double kStrayReach = 1;
// Even a piece of a stroke needs an explanation if it covers this share of the box.
constexpr double kStrayInk = 0.05;

// The pen marks on a part of the sheet, redrawn flat with kBoxPixels to a box.
class PenCanvas {
 public:
  PenCanvas(Point topLeft, Point bottomRight)
      : left_(static_cast<int>(std::floor(topLeft.x * kBoxPixels)) - kSide / 2 - 2),
        top_(static_cast<int>(std::floor(topLeft.y * kBoxPixels)) - kSide / 2 - 2),
        width_(static_cast<int>(std::ceil(bottomRight.x * kBoxPixels)) + kSide / 2 + 2 - left_),
        height_(static_cast<int>(std::ceil(bottomRight.y * kBoxPixels)) + kSide / 2 + 2 - top_),
        ink_(width_, height_, kUnseen),
        hidden_(width_, height_),
        strokes_(width_, height_) {}

  // Where windows overlap, only ink that no window can explain by its print is from a pen.
  void add(Point position, const Raster<std::uint8_t>& patch, const Raster<std::uint8_t>& print, double inkLevel) {
    const auto [x0, y0] = cornerOf(position);
    for (int y = 0; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        std::int16_t& ink = ink_.at(x0 + x, y0 + y);
        const auto here = static_cast<std::int16_t>(patch.at(x, y) - print.at(x, y));
        ink = std::min(ink, here);
        if (print.at(x, y) >= kHidingPrint * inkLevel) hidden_.at(x0 + x, y0 + y) = 1;
      }
    }
  }

  // Finds the strokes. Parts of one stroke count as joined if only print lies between them.
  void trace(double threshold) {
    std::vector<int> queue;
    for (int y = 1; y < height_ - 1; ++y) {
      for (int x = 1; x < width_ - 1; ++x) {
        int sum = 0;
        for (int dy = -1; dy <= 1; ++dy) {
          for (int dx = -1; dx <= 1; ++dx) {
            const int ink = ink_.at(x + dx, y + dy);
            if (ink != kUnseen) sum += ink;
          }
        }
        if (sum > threshold * 9) strokes_.at(x, y) = 1;
      }
    }
    Raster<std::uint8_t> steps(width_, height_);
    parents_.assign(1, 0);
    for (int y = 1; y < height_ - 1; ++y) {
      for (int x = 1; x < width_ - 1; ++x) {
        if (strokes_.at(x, y) == 0) continue;
        strokes_.at(x, y) = static_cast<int>(parents_.size());
        parents_.push_back(strokes_.at(x, y));
        queue.push_back(y * width_ + x);
      }
    }
    for (std::size_t i = 0; i < queue.size(); ++i) {
      const int x = queue[i] % width_;
      const int y = queue[i] / width_;
      if (x < 1 || y < 1 || x >= width_ - 1 || y >= height_ - 1) continue;
      const int stroke = strokes_.at(x, y);
      const int step = steps.at(x, y);
      for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
          int& other = strokes_.at(x + dx, y + dy);
          if (other != 0) {
            join(stroke, other);
          } else if (hidden_.at(x + dx, y + dy) != 0 && step < kHiddenGap) {
            other = stroke;
            steps.at(x + dx, y + dy) = static_cast<std::uint8_t>(step + 1);
            queue.push_back((y + dy) * width_ + x + dx);
          }
        }
      }
    }
    extents_.assign(parents_.size(), {1e9, 1e9, -1e9, -1e9});
    for (int y = 0; y < height_; ++y) {
      for (int x = 0; x < width_; ++x) {
        int& stroke = strokes_.at(x, y);
        // What was only filled in to cross the print is not ink.
        if (stroke == 0) continue;
        stroke = steps.at(x, y) > 0 ? 0 : rootOf(stroke);
        if (stroke == 0) continue;
        Rect& extent = extents_[static_cast<std::size_t>(stroke)];
        const double px = (left_ + x + 0.5) / kBoxPixels;
        const double py = (top_ + y + 0.5) / kBoxPixels;
        extent = {std::min(extent.left, px), std::min(extent.top, py), std::max(extent.right, px), std::max(extent.bottom, py)};
      }
    }
  }

  // The stroke at a pixel of the window around a place, or 0.
  int strokeAt(Point position, int x, int y) const {
    const auto [x0, y0] = cornerOf(position);
    return strokes_.at(x0 + x, y0 + y);
  }

  bool isHidden(Point position, int x, int y) const {
    const auto [x0, y0] = cornerOf(position);
    return hidden_.at(x0 + x, y0 + y) != 0;
  }

  const Rect& extentOf(int stroke) const { return extents_[static_cast<std::size_t>(stroke)]; }

 private:
  static constexpr std::int16_t kUnseen = 1000;
  static constexpr double kHidingPrint = 0.6;

  std::pair<int, int> cornerOf(Point position) const {
    return {static_cast<int>(std::lround(position.x * kBoxPixels)) - kSide / 2 - left_,
            static_cast<int>(std::lround(position.y * kBoxPixels)) - kSide / 2 - top_};
  }

  int rootOf(int stroke) {
    while (parents_[static_cast<std::size_t>(stroke)] != stroke) {
      int& parent = parents_[static_cast<std::size_t>(stroke)];
      parent = parents_[static_cast<std::size_t>(parent)];
      stroke = parent;
    }
    return stroke;
  }
  void join(int a, int b) { parents_[static_cast<std::size_t>(rootOf(a))] = rootOf(b); }

  int left_;
  int top_;
  int width_;
  int height_;
  Raster<std::int16_t> ink_;
  Raster<std::uint8_t> hidden_;
  Raster<int> strokes_;
  std::vector<int> parents_;
  std::vector<Rect> extents_;
};

// Where a pen drew in the window around one place.
class PenMap {
 public:
  template <typename IsDrawn, typename IsHidden>
  PenMap(IsDrawn isDrawn, IsHidden isHidden) : known_(kSide, kSide), drawn_(kSide, kSide) {
    for (int y = 0; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        known_.at(x, y) = isHidden(x, y) ? 0 : 1;
        if (!isDrawn(x, y)) continue;
        // One pixel wider, because nobody draws a perfect line.
        for (int dy = -1; dy <= 1; ++dy) {
          for (int dx = -1; dx <= 1; ++dx) {
            if (x + dx >= 0 && y + dy >= 0 && x + dx < kSide && y + dy < kSide) drawn_.at(x + dx, y + dy) = 1;
          }
        }
      }
    }
  }

  // The drawn share of the places that `at(0)` to `at(count - 1)` give, in box widths from
  // the middle of the box.
  template <typename At>
  double coverage(int count, At at) const {
    int known = 0;
    int drawn = 0;
    for (int i = 0; i < count; ++i) {
      const Point p = at(i);
      const int x = static_cast<int>(std::floor(kSide / 2.0 + p.x * kBoxPixels));
      const int y = static_cast<int>(std::floor(kSide / 2.0 + p.y * kBoxPixels));
      if (x < 0 || y < 0 || x >= kSide || y >= kSide || known_.at(x, y) == 0) continue;
      ++known;
      drawn += drawn_.at(x, y);
    }
    return known * 3 < count ? 0 : static_cast<double>(drawn) / known;
  }

  // How much of a circle is drawn on, and how far the middle of the ink is from its middle.
  std::pair<double, double> drawnShare(double radius) const {
    int drawn = 0;
    int all = 0;
    Point sum{0, 0};
    for (int y = 0; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        if (distanceFromMiddle(x, y) > radius || known_.at(x, y) == 0) continue;
        ++all;
        if (drawn_.at(x, y) == 0) continue;
        ++drawn;
        sum = {sum.x + x + 0.5 - kSide / 2.0, sum.y + y + 0.5 - kSide / 2.0};
      }
    }
    if (drawn == 0) return {0, 0};
    return {static_cast<double>(drawn) / all, std::hypot(sum.x, sum.y) / drawn / kBoxPixels};
  }

 private:
  Raster<std::uint8_t> known_;
  Raster<std::uint8_t> drawn_;
};

double findLine(const PenMap& pen) {
  constexpr int kSteps = 24;
  double best = 0;
  for (const double side : {-1.0, 1.0}) {
    for (const double angle : {0.55, 0.7, 0.85, 1.0, 1.15}) {
      const Point along{std::cos(angle) * side, std::sin(angle)};
      for (int shift = -4; shift <= 4; ++shift) {
        const double beside = shift * 0.05;
        best = std::max(best, pen.coverage(kSteps, [&](int i) {
          const double t = (i + 0.5) / kSteps - 0.5;
          return Point{along.x * t - along.y * beside, along.y * t + along.x * beside};
        }));
      }
    }
  }
  return best;
}

double findRing(const PenMap& pen) {
  constexpr int kSteps = 32;
  double best = 0;
  for (const double across : {0.65, 0.74, 0.83, 0.92, 1.01, 1.1}) {
    for (const double down : {0.62, 0.71, 0.8, 0.89, 0.98}) {
      for (const double x : {-0.1, 0.0, 0.1}) {
        for (const double y : {-0.1, 0.0, 0.1}) {
          best = std::max(best, pen.coverage(kSteps, [&](int i) {
            const double angle = 2 * std::numbers::pi * i / kSteps;
            return Point{x + across * std::cos(angle), y + down * std::sin(angle)};
          }));
        }
      }
    }
  }
  return best;
}

// Looks for two level lines through a mark that stick out on both sides. On one side at least
// they must stand alone, or the ink beside the place is from the next mark.
double findStrike(const PenMap& pen) {
  constexpr int kSteps = 12;
  double best = 0;
  for (const double slope : {-0.16, -0.08, 0.0, 0.08, 0.16}) {
    const auto part = [&](double from, double to, double y) {
      return pen.coverage(kSteps, [&](int i) {
        const double x = from + (to - from) * i / (kSteps - 1);
        return Point{x, y + slope * x};
      });
    };
    for (int upper = -7; upper <= 1; ++upper) {
      for (int gap = 4; gap <= 8; ++gap) {
        const double y1 = upper * 0.05;
        const double y2 = y1 + gap * 0.05;
        if (y2 > 0.4) continue;
        const auto both = [&](double from, double to) { return std::min(part(from, to, y1), part(from, to, y2)); };
        const double drawn = std::min({both(-0.4, 0.4), both(-0.9, -0.6), both(0.6, 0.9)});
        if (drawn <= best) continue;
        const auto alone = [&](double from, double to) {
          return 1 - std::max(part(from, to, y1 - 0.25), part(from, to, y2 + 0.25));
        };
        best = std::max(best, std::min(drawn, std::max(alone(-0.9, -0.6), alone(0.6, 0.9))));
      }
    }
  }
  return best;
}

// The change in the brightness of the paper across a place and its edge, as a share.
double lightChange(const InkImage& ink, const Box& box) {
  const double scale = static_cast<double>(ink.paper.width) / ink.darkness.width;
  const Point center = centerOf(box);
  const double reach = 0.7 * widthOf(box);
  const auto cell = [&](double at, int size) { return std::clamp(static_cast<int>(at * scale), 0, size - 1); };
  int least = 255;
  int most = 1;
  for (int y = cell(center.y - reach, ink.paper.height); y <= cell(center.y + reach, ink.paper.height); ++y) {
    for (int x = cell(center.x - reach, ink.paper.width); x <= cell(center.x + reach, ink.paper.width); ++x) {
      const int brightness = ink.paper.at(x, y);
      least = std::min(least, brightness);
      most = std::max(most, brightness);
    }
  }
  return 1 - static_cast<double>(least) / most;
}

// The strokes on a place and its edge, with the number of their pixels there.
std::vector<std::pair<int, int>> strokesAround(const PenCanvas& canvas, Point position) {
  std::vector<std::pair<int, int>> strokes;
  for (int y = 0; y < kSide; ++y) {
    for (int x = 0; x < kSide; ++x) {
      const int stroke = canvas.strokeAt(position, x, y);
      if (stroke == 0) continue;
      auto found = std::find_if(strokes.begin(), strokes.end(), [&](const auto& other) { return other.first == stroke; });
      if (found == strokes.end()) found = strokes.insert(strokes.end(), {stroke, 0});
      if (distanceFromMiddle(x, y) < 0.7) ++found->second;
    }
  }
  return strokes;
}

// The row and the option of the closest place, and how far away it is.
std::pair<std::pair<std::size_t, std::size_t>, double> closestPlace(const std::vector<std::vector<Place>>& rows, Point p) {
  std::pair<std::size_t, std::size_t> closest{0, 0};
  double least = 1e9;
  for (std::size_t r = 0; r < rows.size(); ++r) {
    for (std::size_t i = 0; i < rows[r].size(); ++i) {
      const double away = std::hypot(rows[r][i].position.x - p.x, rows[r][i].position.y - p.y);
      if (away >= least) continue;
      least = away;
      closest = {r, i};
    }
  }
  return {closest, least};
}

template <typename Ink, typename IsDrawn, typename IsHidden>
Drawing measure(const Raster<std::uint8_t>& print, double inkLevel, Ink inkAt, IsDrawn isDrawn, IsHidden isHidden) {
  double middle = 0;
  double room = 0;
  for (int y = kAround; y < kSide - kAround; ++y) {
    for (int x = kAround; x < kSide - kAround; ++x) {
      if (distanceFromMiddle(x, y) > kMiddle) continue;
      middle += std::clamp(inkAt(x, y) / inkLevel, 0.0, 1.0);
      // Print hides the pen, so it leaves less room to see it.
      room += std::max(0.0, 1 - print.at(x, y) / inkLevel);
    }
  }
  const PenMap pen(isDrawn, isHidden);
  const auto [near, offset] = pen.drawnShare(0.7);
  return {std::min(1.0, middle / std::max(1.0, room)), findLine(pen), findRing(pen), near, offset};
}


using Rows = std::vector<std::vector<Place>>;

// The places of one option in one section, which share their print and their surroundings.
struct Column {
  std::vector<Raster<std::uint8_t>> patches;
  // A little wider than the print is.
  Raster<std::uint8_t> print;
};

std::vector<Column> redrawColumns(const InkImage& ink, const Rows& rows) {
  std::vector<Column> columns;
  for (const std::vector<Place>& row : rows) {
    columns.resize(std::max(columns.size(), row.size()));
    for (std::size_t i = 0; i < row.size(); ++i) columns[i].patches.push_back(redraw(ink, row[i].box));
  }
  return columns;
}

// Finds the print of one option in all sections.
PrintLook findPrint(std::vector<std::vector<Column>>& sections, std::size_t option, double inkLevel) {
  using Patches = std::vector<const Raster<std::uint8_t>*>;
  const auto add = [](const Column& column, Patches& list) {
    for (const Raster<std::uint8_t>& patch : column.patches) list.push_back(&patch);
  };
  Patches all;
  for (const std::vector<Column>& section : sections) {
    if (section.size() > option) add(section[option], all);
  }
  PrintLook look{sharedPrint(all, kUsualShare), 0};
  const Raster<std::uint8_t> clean = sharedPrint(all, kCleanShare);
  int pixels = 0;
  for (int y = 0; y < kSide; ++y) {
    for (int x = 0; x < kSide; ++x) {
      if (distanceFromMiddle(x, y) > kMiddle) continue;
      look.middle += clean.at(x, y) / inkLevel;
      ++pixels;
    }
  }
  look.middle /= pixels;
  for (std::vector<Column>& section : sections) {
    if (section.size() <= option) continue;
    Patches list;
    add(section[option], list);
    Raster<std::uint8_t> print = sharedPrint(list, kCleanShare);
    // All sections know the print of the place, and this one knows what is around it.
    for (int y = kAround; y < kSide - kAround; ++y) {
      for (int x = kAround; x < kSide - kAround; ++x) print.at(x, y) = std::min(print.at(x, y), clean.at(x, y));
    }
    section[option].print = widen(print);
  }
  return look;
}

PenCanvas traceStrokes(const InkImage& ink, const Rows& rows, const std::vector<Column>& columns) {
  Point topLeft = rows.front().front().position;
  Point bottomRight = topLeft;
  for (const std::vector<Place>& row : rows) {
    for (const Place& place : row) {
      topLeft = {std::min(topLeft.x, place.position.x), std::min(topLeft.y, place.position.y)};
      bottomRight = {std::max(bottomRight.x, place.position.x), std::max(bottomRight.y, place.position.y)};
    }
  }
  PenCanvas canvas(topLeft, bottomRight);
  for (std::size_t r = 0; r < rows.size(); ++r) {
    for (std::size_t i = 0; i < rows[r].size(); ++i) {
      canvas.add(rows[r][i].position, columns[i].patches[r], columns[i].print, ink.inkLevel);
    }
  }
  canvas.trace(std::max(kFaintestPen * ink.inkLevel, 2 * ink.noiseLevel));
  return canvas;
}

struct Strokes {
  // The one with the most ink on the place, or 0.
  int main = 0;
  // Those that belong to places in other rows.
  std::vector<int> foreign;
};

// Tells which strokes reach into place `i` of row `r`, and what they say about it.
Strokes sortStrokes(const PenCanvas& canvas, const Rows& rows, std::size_t r, std::size_t i, PenView& view) {
  const Point position = rows[r][i].position;
  Strokes result;
  int mostPixels = 0;
  for (const auto& [stroke, pixels] : strokesAround(canvas, position)) {
    const Rect& extent = canvas.extentOf(stroke);
    const Point center{extent.centerX(), extent.centerY()};
    const double size = std::max(extent.width(), extent.height());
    const double offset = std::hypot(center.x - position.x, center.y - position.y);
    const auto [owner, away] = closestPlace(rows, center);
    if (pixels > mostPixels) {
      mostPixels = pixels;
      result.main = stroke;
      view.isJoined = size > kLargestSingle;
    }
    if (offset < kCentered) {
      view.isCentered = view.isCentered || (size >= kSmallestStroke && size <= kLargestStroke);
    } else if (size <= kLargestStroke && away < kSurelyCentered && owner.first != r) {
      result.foreign.push_back(stroke);
    } else if (away >= kCentered) {
      const bool isMark = size >= kSmallestMark && size <= kLargestStroke && away < kStrayReach;
      const bool isPiece = size <= kLargestSingle && pixels > kStrayInk * kBoxPixels * kBoxPixels;
      view.hasStray = view.hasStray || isPiece || (isMark && owner == std::pair{r, i});
    }
  }
  return result;
}

PenView viewPlace(const InkImage& ink, const PenCanvas& canvas, const Place& place, const Raster<std::uint8_t>& patch,
                  const Raster<std::uint8_t>& print, const std::vector<int>& foreign, PenView view) {
  const auto isHidden = [&](int x, int y) { return canvas.isHidden(place.position, x, y); };
  const auto isDrawn = [&](int x, int y) { return canvas.strokeAt(place.position, x, y) != 0; };
  const auto isOwn = [&](int x, int y) {
    const int stroke = canvas.strokeAt(place.position, x, y);
    return stroke != 0 && std::find(foreign.begin(), foreign.end(), stroke) == foreign.end();
  };
  const auto inkHere = [&](int x, int y) { return static_cast<double>(patch.at(x, y) - print.at(x, y)); };
  const auto ownInk = [&](int x, int y) { return !isDrawn(x, y) || isOwn(x, y) ? inkHere(x, y) : 0.0; };
  view.all = measure(print, ink.inkLevel, inkHere, isDrawn, isHidden);
  view.own = foreign.empty() ? view.all : measure(print, ink.inkLevel, ownInk, isOwn, isHidden);
  view.strike = findStrike(PenMap(isOwn, isHidden));
  view.shade = lightChange(ink, place.box);
  return view;
}

// Compares the places in different rows that one stroke crosses.
void findOutdone(const Rows& rows, const std::vector<std::vector<int>>& mainStrokes, std::vector<std::vector<PenView>>& views) {
  const auto isOutdone = [&](std::size_t r, std::size_t i) {
    const Point here = rows[r][i].position;
    for (std::size_t other = 0; other < rows.size(); ++other) {
      if (other == r) continue;
      for (std::size_t k = 0; k < rows[other].size(); ++k) {
        const Point there = rows[other][k].position;
        if (mainStrokes[other][k] == mainStrokes[r][i] && std::hypot(there.x - here.x, there.y - here.y) < kStrokeReach &&
            views[r][i].own.middle < kLeastOfPair * views[other][k].own.middle) {
          return true;
        }
      }
    }
    return false;
  };
  for (std::size_t r = 0; r < rows.size(); ++r) {
    for (std::size_t i = 0; i < rows[r].size(); ++i) views[r][i].isOutdone = views[r][i].isJoined && isOutdone(r, i);
  }
}

}

PenTable viewPens(const InkImage& ink, const std::vector<std::vector<std::vector<Place>>>& sections) {
  std::vector<std::vector<Column>> columns;
  std::size_t options = 0;
  for (const Rows& rows : sections) {
    columns.push_back(redrawColumns(ink, rows));
    options = std::max(options, columns.back().size());
  }
  PenTable table;
  table.noise = ink.noiseLevel / ink.inkLevel;
  for (std::size_t option = 0; option < options; ++option) table.looks.push_back(findPrint(columns, option, ink.inkLevel));

  for (std::size_t s = 0; s < sections.size(); ++s) {
    const Rows& rows = sections[s];
    const PenCanvas canvas = traceStrokes(ink, rows, columns[s]);
    std::vector<std::vector<int>> mainStrokes(rows.size());
    std::vector<std::vector<PenView>> views(rows.size());
    for (std::size_t r = 0; r < rows.size(); ++r) {
      for (std::size_t i = 0; i < rows[r].size(); ++i) {
        const Raster<std::uint8_t>& patch = columns[s][i].patches[r];
        PenView view;
        const Strokes strokes = sortStrokes(canvas, rows, r, i, view);
        view = viewPlace(ink, canvas, rows[r][i], patch, columns[s][i].print, strokes.foreign, view);
        view.print = correlatePrint(table.looks[i].print, 1, [&](int x, int y) { return patch.at(x, y); });
        view.isInShortBlock = std::ssize(rows) < kFewestRows;
        views[r].push_back(view);
        mainStrokes[r].push_back(strokes.main);
      }
    }
    findOutdone(rows, mainStrokes, views);
    std::move(views.begin(), views.end(), std::back_inserter(table.rows));
  }
  return table;
}

double comparePrint(const InkImage& ink, const Box& place, const PrintLook& look) {
  // Every second pixel is enough to know a letter.
  return correlatePrint(look.print, 2, [&](int x, int y) { return inkAt(ink, place, x, y); });
}

PrintShape shrinkPrint(const PrintLook& look) {
  constexpr int kSize = 16;
  constexpr int kStep = kBoxPixels / kSize;
  PrintShape shape{};
  for (int y = 0; y < kSize; ++y) {
    for (int x = 0; x < kSize; ++x) {
      int sum = 0;
      for (int dy = 0; dy < kStep; ++dy) {
        for (int dx = 0; dx < kStep; ++dx) sum += look.print.at(kAround + x * kStep + dx, kAround + y * kStep + dy);
      }
      shape.darkness[static_cast<std::size_t>(y * kSize + x)] = static_cast<std::uint8_t>(sum / (kStep * kStep));
    }
  }
  return shape;
}

}
