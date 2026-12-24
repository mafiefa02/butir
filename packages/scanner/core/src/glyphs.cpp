#include "glyphs.hpp"

#include "glyph_table.hpp"
#include "image.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <utility>

namespace butir::scanner {

namespace {

constexpr int kRows = kGlyphGrid;
constexpr int kNumberColumns = 32;
constexpr int kCharactersPerFont = 16;
constexpr int kFonts = static_cast<int>(std::size(kGlyphShapes)) / kCharactersPerFont;
// How much a doubled or halved width counts against a match.
constexpr double kWidthPenalty = 0.25;
// The dot in "12." relative to the height of the digits.
constexpr double kDotGap = 0.12;
constexpr double kDotSize = 0.14;

static_assert(kGlyphGrid * kGlyphGrid == 256 && kGlyphGrid * kNumberColumns == 512);

void normalize(std::span<float> values) {
  float mean = 0;
  for (const float value : values) mean += value;
  mean /= static_cast<float>(values.size());
  float energy = 0;
  for (float& value : values) {
    value -= mean;
    energy += value * value;
  }
  if (energy <= 0) return;
  const float scale = 1 / std::sqrt(energy);
  for (float& value : values) value *= scale;
}

// A phone photo is never as sharp as the font, so the shapes are softened a little.
void soften(std::span<float> values, int columns) {
  const std::vector<float> before(values.begin(), values.end());
  for (int y = 0; y < kRows; ++y) {
    for (int x = 0; x < columns; ++x) {
      float sum = 0;
      for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
          if (y + dy < 0 || y + dy >= kRows || x + dx < 0 || x + dx >= columns) continue;
          const float weight = static_cast<float>((2 - std::abs(dx)) * (2 - std::abs(dy))) / 16;
          sum += weight * before[static_cast<std::size_t>((y + dy) * columns + x + dx)];
        }
      }
      values[static_cast<std::size_t>(y * columns + x)] = sum;
    }
  }
}

void readCells(const Raster<std::uint8_t>& darkness, const Rect& box, std::span<float> values,
               int columns) {
  const double cellWidth = box.width() / columns;
  const double cellHeight = box.height() / kRows;
  for (int y = 0; y < kRows; ++y) {
    for (int x = 0; x < columns; ++x) {
      double sum = 0;
      for (const double dy : {0.25, 0.75}) {
        for (const double dx : {0.25, 0.75}) {
          sum += sample(darkness, box.left + (x + dx) * cellWidth, box.top + (y + dy) * cellHeight);
        }
      }
      values[static_cast<std::size_t>(y * columns + x)] = static_cast<float>(sum);
    }
  }
  normalize(values);
}

double correlation(std::span<const float> a, std::span<const float> b) {
  // Separate sums let the compiler use vector instructions without changing the result.
  constexpr std::size_t kLanes = 16;
  std::array<float, kLanes> sums{};
  for (std::size_t i = 0; i + kLanes <= a.size(); i += kLanes) {
    for (std::size_t lane = 0; lane < kLanes; ++lane) sums[lane] += a[i + lane] * b[i + lane];
  }
  float sum = 0;
  for (const float part : sums) sum += part;
  return sum;
}

double widthPenalty(double a, double b) {
  if (a <= 0 || b <= 0) return 1;
  return kWidthPenalty * std::abs(std::log2(a / b));
}

const GlyphShape& shapeOf(int font, char character) {
  const int position = character >= 'A' ? character - 'A' : character - '0' + 6;
  return kGlyphShapes[font * kCharactersPerFont + position];
}

// Blur makes a letter soft and its box a little too large. Each glyph is kept as it looks
// under several amounts of both.
constexpr int kMargins = 2;
constexpr int kBlurs = 3;
constexpr int kVariants = kMargins * kBlurs;

std::vector<GlyphPatch> makeGlyphs() {
  std::vector<GlyphPatch> patches;
  for (const GlyphShape& shape : kGlyphShapes) {
    for (int margin = 0; margin < kMargins; ++margin) {
      GlyphPatch patch;
      const double cell = static_cast<double>(kGlyphGrid) / (kGlyphGrid - 2 * margin);
      for (int y = margin; y < kGlyphGrid - margin; ++y) {
        for (int x = margin; x < kGlyphGrid - margin; ++x) {
          const int fromX = static_cast<int>((x - margin + 0.5) * cell);
          const int fromY = static_cast<int>((y - margin + 0.5) * cell);
          patch.values[static_cast<std::size_t>(y * kGlyphGrid + x)] =
              static_cast<float>(shape.pixels[fromY * kGlyphGrid + fromX] - '0');
        }
      }
      patch.widthToHeight = static_cast<double>(shape.width);
      for (int blur = 0; blur < kBlurs; ++blur) {
        soften(patch.values, kGlyphGrid);
        GlyphPatch normal = patch;
        normalize(normal.values);
        patches.push_back(normal);
      }
    }
  }
  return patches;
}

NumberPatch composeNumber(int font, const std::string& digits, bool hasDot, int margin) {
  struct Placed {
    const GlyphShape* shape;
    double left;
  };
  std::vector<Placed> placed;
  double pen = 0;
  for (const char digit : digits) {
    const GlyphShape& shape = shapeOf(font, digit);
    placed.push_back({&shape, pen + static_cast<double>(shape.bearing)});
    pen += static_cast<double>(shape.advance);
  }
  const double left = placed.front().left;
  const double digitsRight = placed.back().left + static_cast<double>(placed.back().shape->width);
  const double right = digitsRight + (hasDot ? kDotGap + kDotSize : 0);
  NumberPatch patch;
  patch.widthToHeight = right - left;
  constexpr int kSteps = 4;
  const int columns = kNumberColumns - 2 * margin;
  const int rows = kRows - 2 * margin;
  for (int x = 0; x < columns; ++x) {
    for (int step = 0; step < kSteps; ++step) {
      const double at = left + (x + (step + 0.5) / kSteps) * (right - left) / columns;
      if (at >= digitsRight + kDotGap) {
        for (int y = static_cast<int>(rows * (1 - kDotSize)); y < rows; ++y) {
          patch.values[static_cast<std::size_t>((y + margin) * kNumberColumns + x + margin)] += 9;
        }
      }
      for (const Placed& glyph : placed) {
        const double inside = (at - glyph.left) / static_cast<double>(glyph.shape->width);
        if (inside < 0 || inside >= 1) continue;
        const int column = static_cast<int>(inside * kGlyphGrid);
        for (int y = 0; y < rows; ++y) {
          const int from = static_cast<int>((y + 0.5) * kGlyphGrid / rows);
          patch.values[static_cast<std::size_t>((y + margin) * kNumberColumns + x + margin)] +=
              static_cast<float>(glyph.shape->pixels[from * kGlyphGrid + column] - '0');
        }
      }
    }
  }
  return patch;
}

}

GlyphPatch readGlyph(const Raster<std::uint8_t>& darkness, const Rect& box) {
  GlyphPatch patch;
  readCells(darkness, box, patch.values, kRows);
  patch.widthToHeight = box.width() / std::max(1.0, box.height());
  return patch;
}

double correlate(const GlyphPatch& a, const GlyphPatch& b) {
  return correlation(a.values, b.values);
}

double matchGlyph(const GlyphPatch& patch, char character) {
  static const std::vector<GlyphPatch> glyphs = makeGlyphs();
  double best = -1;
  for (int font = 0; font < kFonts; ++font) {
    const auto index = static_cast<std::size_t>(&shapeOf(font, character) - kGlyphShapes);
    const double penalty =
        widthPenalty(patch.widthToHeight, static_cast<double>(kGlyphShapes[index].width));
    for (std::size_t variant = 0; variant < kVariants; ++variant) {
      const GlyphPatch& glyph = glyphs[index * kVariants + variant];
      best = std::max(best, correlation(patch.values, glyph.values) - penalty);
    }
  }
  return best;
}

NumberPatch readNumber(const Raster<std::uint8_t>& darkness, const Rect& box) {
  NumberPatch patch;
  readCells(darkness, box, patch.values, kNumberColumns);
  patch.widthToHeight = box.width() / std::max(1.0, box.height());
  return patch;
}

NumberShapes::NumberShapes(int highest) {
  for (int number = 0; number <= highest; ++number) {
    std::vector<NumberPatch> fonts;
    for (int font = 0; font < kFonts; ++font) {
      // In a blurred photo the dot after a number becomes part of its last digit.
      for (const auto& [hasDot, margin] : {std::pair{false, 0}, {false, 1}, {true, 0}, {true, 1}}) {
        NumberPatch patch = composeNumber(font, std::to_string(number), hasDot, margin);
        for (int blur = 0; blur < kBlurs; ++blur) {
          soften(patch.values, kNumberColumns);
          NumberPatch normal = patch;
          normalize(normal.values);
          fonts.push_back(normal);
        }
      }
    }
    shapes_.push_back(std::move(fonts));
  }
}

double NumberShapes::match(const NumberPatch& patch, int number) const {
  if (number < 0 || number > highest()) return -1;
  double best = -1;
  for (const NumberPatch& shape : shapes_[static_cast<std::size_t>(number)]) {
    best = std::max(best, correlation(patch.values, shape.values) -
                              widthPenalty(patch.widthToHeight, shape.widthToHeight));
  }
  return best;
}

}
