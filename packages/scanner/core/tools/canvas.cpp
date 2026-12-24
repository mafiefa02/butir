#include "canvas.hpp"

#include "random.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace butir::tools {

const Fonts& fonts() {
  static const Fonts loaded{
      .serif = Font{BUTIR_LIBERATION_FOLDER "/LiberationSerif-Regular.ttf"},
      .serifBold = Font{BUTIR_LIBERATION_FOLDER "/LiberationSerif-Bold.ttf"},
      .sans = Font{BUTIR_LIBERATION_FOLDER "/LiberationSans-Regular.ttf"},
      .sansBold = Font{BUTIR_LIBERATION_FOLDER "/LiberationSans-Bold.ttf"},
      .carlito = Font{BUTIR_CARLITO_FOLDER "/Carlito-Regular.ttf"},
      .handwriting = Font{BUTIR_PATRICK_HAND_FOLDER "/PatrickHand-Regular.ttf"},
  };
  return loaded;
}

namespace {

constexpr std::uint64_t kGrainSeed = 0x6275746972;

double distanceToSegment(Point point, Point from, Point to) {
  const double dx = to.x - from.x;
  const double dy = to.y - from.y;
  const double length = dx * dx + dy * dy;
  const double t =
      length == 0 ? 0
                  : std::clamp(((point.x - from.x) * dx + (point.y - from.y) * dy) / length, 0.0, 1.0);
  return std::hypot(point.x - from.x - t * dx, point.y - from.y - t * dy);
}

}

void Canvas::blend(int x, int y, double coverage, Ink ink) {
  double alpha = coverage * ink.opacity;
  if (ink.grain > 0) alpha *= 1 - ink.grain * noiseAt(kGrainSeed, x, y);
  std::uint8_t* pixel = image_.at(x, y);
  const std::uint8_t target[]{ink.color.red, ink.color.green, ink.color.blue};
  for (int channel = 0; channel < 3; ++channel) {
    const auto from = static_cast<double>(pixel[channel]);
    pixel[channel] = static_cast<std::uint8_t>(std::lround(from + alpha * (target[channel] - from)));
  }
}

template <typename Coverage>
void Canvas::paint(double left, double top, double right, double bottom, Ink ink, Coverage coverage) {
  const int x0 = std::max(0, static_cast<int>(std::floor(left)));
  const int y0 = std::max(0, static_cast<int>(std::floor(top)));
  const int x1 = std::min(image_.width, static_cast<int>(std::ceil(right)));
  const int y1 = std::min(image_.height, static_cast<int>(std::ceil(bottom)));
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const double covered = std::clamp<double>(coverage(x, y), 0, 1);
      if (covered > 0) blend(x, y, covered, ink);
    }
  }
}

void Canvas::fillRect(Point topLeft, Point bottomRight, Ink ink) {
  paint(topLeft.x, topLeft.y, bottomRight.x, bottomRight.y, ink, [&](int x, int y) {
    const double across = std::min(bottomRight.x, x + 1.0) - std::max(topLeft.x, static_cast<double>(x));
    const double down = std::min(bottomRight.y, y + 1.0) - std::max(topLeft.y, static_cast<double>(y));
    return across * down;
  });
}

void Canvas::strokeRect(Point topLeft, Point bottomRight, double width, Ink ink) {
  const double half = width / 2;
  const double left = topLeft.x - half;
  const double right = bottomRight.x + half;
  fillRect({left, topLeft.y - half}, {right, topLeft.y + half}, ink);
  fillRect({left, bottomRight.y - half}, {right, bottomRight.y + half}, ink);
  fillRect({left, topLeft.y + half}, {topLeft.x + half, bottomRight.y - half}, ink);
  fillRect({bottomRight.x - half, topLeft.y + half}, {right, bottomRight.y - half}, ink);
}

void Canvas::strokeCircle(Point centre, double radius, double width, Ink ink) {
  const double reach = radius + width / 2 + 1;
  paint(centre.x - reach, centre.y - reach, centre.x + reach, centre.y + reach, ink, [&](int x, int y) {
    const double distance = std::hypot(x + 0.5 - centre.x, y + 0.5 - centre.y);
    return width / 2 + 0.5 - std::abs(distance - radius);
  });
}

void Canvas::line(Point from, Point to, double width, Ink ink) {
  polyline(std::array{from, to}, width, ink);
}

void Canvas::polyline(std::span<const Point> points, double width, Ink ink) {
  const auto [left, right] = std::ranges::minmax(points, {}, &Point::x);
  const auto [top, bottom] = std::ranges::minmax(points, {}, &Point::y);
  const double reach = width / 2 + 1;
  paint(left.x - reach, top.y - reach, right.x + reach, bottom.y + reach, ink, [&](int x, int y) {
    double distance = std::numeric_limits<double>::max();
    for (std::size_t i = 1; i < points.size(); ++i) {
      distance = std::min(distance, distanceToSegment({x + 0.5, y + 0.5}, points[i - 1], points[i]));
    }
    return width / 2 + 0.5 - distance;
  });
}

double Canvas::text(const Font& font, double size, Point start, std::string_view text, Ink ink) {
  double x = start.x;
  for (const char character : text) {
    const Glyph glyph = font.draw(character, size, x, start.y);
    paint(glyph.left, glyph.top, glyph.left + glyph.width, glyph.top + glyph.height, ink,
          [&](int column, int row) {
            const auto index = static_cast<std::size_t>((row - glyph.top) * glyph.width + column - glyph.left);
            return glyph.coverage[index] / 255.0;
          });
    x += font.textWidth({&character, 1}, size);
  }
  return x;
}

}
