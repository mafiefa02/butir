#include "image.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace butir::scanner {

namespace {

constexpr int kPaperCell = 4;
// Ink wider than this share of the long side counts as dark paper, for example a banner.
constexpr double kWidestInk = 1.0 / 40;
constexpr double kInkShareOfLevel = 0.4;
constexpr double kNoiseMargin = 3.5;
constexpr double kFaintestInk = 14;
constexpr double kFaintestPrint = 35;
// Relative to the darkness of solid print.
constexpr double kSoftestEdge = 0.2;
constexpr double kMostNoise = 0.17;

struct Span {
  int first;
  std::vector<float> weights;
};

// How much every source pixel adds to each target pixel along one axis.
std::vector<Span> averagingSpans(int source, int target) {
  const double step = static_cast<double>(source) / target;
  std::vector<Span> spans(static_cast<std::size_t>(target));
  for (int i = 0; i < target; ++i) {
    const double from = i * step;
    const double to = std::min<double>(source, (i + 1) * step);
    Span& span = spans[static_cast<std::size_t>(i)];
    span.first = static_cast<int>(from);
    for (int s = span.first; s < source && s < to; ++s) {
      const double share = std::min<double>(to, s + 1.0) - std::max<double>(from, s);
      span.weights.push_back(static_cast<float>(share / (to - from)));
    }
  }
  return spans;
}

template <typename Pick>
Raster<std::uint8_t> slide(const Raster<std::uint8_t>& image, int radius, Pick pick) {
  Raster<std::uint8_t> across(image.width, image.height);
  for (int y = 0; y < image.height; ++y) {
    for (int x = 0; x < image.width; ++x) {
      std::uint8_t value = image.at(x, y);
      const int last = std::min(image.width - 1, x + radius);
      for (int i = std::max(0, x - radius); i <= last; ++i) value = pick(value, image.at(i, y));
      across.at(x, y) = value;
    }
  }
  Raster<std::uint8_t> result = across;
  for (int y = 0; y < image.height; ++y) {
    std::uint8_t* out = result.row(y);
    const int last = std::min(image.height - 1, y + radius);
    for (int i = std::max(0, y - radius); i <= last; ++i) {
      const std::uint8_t* in = across.row(i);
      for (int x = 0; x < image.width; ++x) out[x] = pick(out[x], in[x]);
    }
  }
  return result;
}

Raster<std::uint8_t> blur3(const Raster<std::uint8_t>& image) {
  Raster<std::uint8_t> result(image.width, image.height);
  for (int y = 0; y < image.height; ++y) {
    for (int x = 0; x < image.width; ++x) {
      int sum = 0;
      for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
          sum += image.at(std::clamp(x + dx, 0, image.width - 1),
                          std::clamp(y + dy, 0, image.height - 1));
        }
      }
      result.at(x, y) = static_cast<std::uint8_t>((sum + 4) / 9);
    }
  }
  return result;
}

// Growing the bright areas and shrinking them back removes ink but keeps shadow edges.
Raster<std::uint8_t> paperBrightness(const Raster<std::uint8_t>& gray) {
  const int width = std::max(1, gray.width / kPaperCell);
  const int height = std::max(1, gray.height / kPaperCell);
  const GrayImageView view{gray.pixels.data(), gray.width, gray.height, gray.width};
  Raster<std::uint8_t> small = shrink(view, std::max(width, height));
  const int longSide = std::max(small.width, small.height);
  const int radius = std::max(1, static_cast<int>(std::ceil(longSide * kWidestInk / 2)));
  small = slide(small, radius, [](std::uint8_t a, std::uint8_t b) { return std::max(a, b); });
  small = slide(small, radius, [](std::uint8_t a, std::uint8_t b) { return std::min(a, b); });
  return blur3(small);
}

double percentile(const std::array<std::int64_t, 256>& histogram, double share) {
  std::int64_t total = 0;
  for (const std::int64_t count : histogram) total += count;
  std::int64_t left = static_cast<std::int64_t>(static_cast<double>(total) * share);
  for (int value = 0; value < 256; ++value) {
    left -= histogram[static_cast<std::size_t>(value)];
    if (left < 0) return value;
  }
  return 255;
}

}

double InkImage::threshold() const {
  return std::max({kFaintestInk, inkLevel * kInkShareOfLevel, noiseLevel * kNoiseMargin});
}

bool InkImage::isReadable() const {
  return inkLevel >= kFaintestPrint && sharpestStep >= kSoftestEdge * inkLevel &&
         noiseLevel <= kMostNoise * inkLevel;
}

Raster<std::uint8_t> shrink(const GrayImageView& photo, int longSide) {
  const double scale =
      std::min(1.0, static_cast<double>(longSide) / std::max(photo.width, photo.height));
  const int width = std::max(1, static_cast<int>(std::lround(photo.width * scale)));
  const int height = std::max(1, static_cast<int>(std::lround(photo.height * scale)));
  Raster<std::uint8_t> result(width, height);
  const std::vector<Span> columns = averagingSpans(photo.width, width);
  const std::vector<Span> rows = averagingSpans(photo.height, height);
  std::vector<float> sums(static_cast<std::size_t>(width));
  for (int y = 0; y < height; ++y) {
    std::fill(sums.begin(), sums.end(), 0.0F);
    const Span& span = rows[static_cast<std::size_t>(y)];
    for (std::size_t i = 0; i < span.weights.size(); ++i) {
      const std::uint8_t* line =
          photo.pixels + (span.first + static_cast<std::ptrdiff_t>(i)) * photo.bytesPerRow;
      for (int x = 0; x < width; ++x) {
        const Span& across = columns[static_cast<std::size_t>(x)];
        float sum = 0;
        for (std::size_t k = 0; k < across.weights.size(); ++k) {
          sum += across.weights[k] * static_cast<float>(line[across.first + static_cast<int>(k)]);
        }
        sums[static_cast<std::size_t>(x)] += sum * span.weights[i];
      }
    }
    std::uint8_t* out = result.row(y);
    for (int x = 0; x < width; ++x) {
      out[x] = static_cast<std::uint8_t>(std::min(255.0F, sums[static_cast<std::size_t>(x)] + 0.5F));
    }
  }
  return result;
}

InkImage separateInk(const Raster<std::uint8_t>& gray) {
  InkImage result;
  result.paper = paperBrightness(gray);
  const Raster<std::uint8_t>& paper = result.paper;
  result.darkness = Raster<std::uint8_t>(gray.width, gray.height);
  std::array<std::int64_t, 256> levels{};
  std::array<std::int64_t, 256> steps{};
  const double stepX = static_cast<double>(paper.width) / gray.width;
  const double stepY = static_cast<double>(paper.height) / gray.height;
  std::vector<float> line(static_cast<std::size_t>(paper.width));
  for (int y = 0; y < gray.height; ++y) {
    const double sy = std::clamp((y + 0.5) * stepY - 0.5, 0.0, paper.height - 1.0);
    const int y0 = static_cast<int>(sy);
    const int y1 = std::min(paper.height - 1, y0 + 1);
    const float fy = static_cast<float>(sy - y0);
    for (int x = 0; x < paper.width; ++x) {
      line[static_cast<std::size_t>(x)] =
          static_cast<float>(paper.at(x, y0)) * (1 - fy) + static_cast<float>(paper.at(x, y1)) * fy;
    }
    int previous = 0;
    for (int x = 0; x < gray.width; ++x) {
      const double sx = std::clamp((x + 0.5) * stepX - 0.5, 0.0, paper.width - 1.0);
      const std::size_t x0 = static_cast<std::size_t>(sx);
      const std::size_t x1 = std::min(line.size() - 1, x0 + 1);
      const float fx = static_cast<float>(sx - static_cast<double>(x0));
      const float bright = std::max(1.0F, line[x0] * (1 - fx) + line[x1] * fx);
      const float dark = 255.0F * (1.0F - static_cast<float>(gray.at(x, y)) / bright);
      const int value = static_cast<int>(std::clamp(dark, 0.0F, 255.0F));
      result.darkness.at(x, y) = static_cast<std::uint8_t>(value);
      ++levels[static_cast<std::size_t>(value)];
      ++steps[static_cast<std::size_t>(std::abs(value - previous))];
      previous = value;
    }
  }
  result.inkLevel = percentile(levels, 0.985);
  result.sharpestStep = percentile(steps, 0.995);
  result.noiseLevel = percentile(steps, 0.5) / 0.95;
  return result;
}

Raster<std::uint8_t> warp(const Raster<std::uint8_t>& image, const Homography& toSource,
                          int width, int height) {
  Raster<std::uint8_t> result(width, height);
  for (int y = 0; y < height; ++y) {
    std::uint8_t* out = result.row(y);
    for (int x = 0; x < width; ++x) {
      const Point p = toSource.apply({x + 0.5, y + 0.5});
      out[x] = static_cast<std::uint8_t>(sample(image, p.x, p.y) + 0.5);
    }
  }
  return result;
}

// Turns the image a quarter turn clockwise.
Raster<std::uint8_t> rotateQuarter(const Raster<std::uint8_t>& image) {
  // Small tiles keep both images in the processor's cache.
  constexpr int kTile = 32;
  Raster<std::uint8_t> result(image.height, image.width);
  for (int top = 0; top < image.height; top += kTile) {
    for (int left = 0; left < image.width; left += kTile) {
      for (int y = top; y < std::min(image.height, top + kTile); ++y) {
        for (int x = left; x < std::min(image.width, left + kTile); ++x) {
          result.at(image.height - 1 - y, x) = image.at(x, y);
        }
      }
    }
  }
  return result;
}

}
