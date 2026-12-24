#include "marks.hpp"

#include "page_writer.hpp"

#include <cmath>
#include <numbers>
#include <vector>

namespace butir::tools {

namespace {

Point near(Point point, double spread, Random& random) {
  return {point.x + spread * random.normal(), point.y + spread * random.normal()};
}

// A hand-drawn line misses its ends by about `spread` and bends a little.
void drawStroke(Canvas& canvas, const Pen& pen, Point from, Point to, double spread, Random& random) {
  from = near(from, spread, random);
  to = near(to, spread, random);
  const double bend = 0.08 * random.normal();
  const Point middle{(from.x + to.x) / 2 + bend * (to.y - from.y), (from.y + to.y) / 2 - bend * (to.x - from.x)};
  std::vector<Point> path;
  constexpr int kSteps = 6;
  for (int i = 0; i <= kSteps; ++i) {
    const double t = static_cast<double>(i) / kSteps;
    const auto curve = [t](double a, double b, double c) {
      return (1 - t) * (1 - t) * a + 2 * t * (1 - t) * (2 * b - (a + c) / 2) + t * t * c;
    };
    path.push_back({curve(from.x, middle.x, to.x), curve(from.y, middle.y, to.y)});
  }
  canvas.polyline(path, pen.width, pen.ink);
}

}

Pen choosePen(Random& random) {
  const double kind = random.uniform(0, 1);
  if (kind < 0.45) {
    return {{.color = {70, 70, 74}, .opacity = random.uniform(0.6, 0.9), .grain = 0.55}, mm(random.uniform(0.4, 0.8))};
  }
  const double width = mm(random.uniform(0.3, 0.6));
  if (kind < 0.8) return {{.color = {28, 44, 150}, .opacity = 0.92, .grain = 0.08}, width};
  return {{.color = {22, 22, 28}, .opacity = 0.94, .grain = 0.08}, width};
}

void drawMark(Canvas& canvas, const Pen& pen, Mark mark, Point centre, double size, Random& random) {
  const Point middle = near(centre, size * 0.07, random);
  switch (mark) {
    case Mark::kShade: {
      // Scribble from side to side, down the bubble.
      const double radius = size / 2 * random.uniform(0.75, 1.1);
      const double step = pen.width * random.uniform(0.6, 1.1);
      std::vector<Point> path;
      double side = random.sign();
      for (double y = -radius; y <= radius; y += step, side = -side) {
        const double reach = std::sqrt(radius * radius - y * y) * random.uniform(0.75, 1.1);
        path.push_back({middle.x + side * reach, middle.y + y + side * step / 2});
      }
      canvas.polyline(path, pen.width, pen.ink);
      return;
    }
    case Mark::kCross:
    case Mark::kSlash: {
      // One student in ten draws large crosses that reach the next row.
      const double half = size * (random.chance(0.1) ? random.uniform(0.9, 1.3) : random.uniform(0.5, 0.85));
      const double spread = half * 0.15;
      drawStroke(canvas, pen, {middle.x + half * 0.9, middle.y - half},
                 {middle.x - half * 0.9, middle.y + half}, spread, random);
      if (mark == Mark::kCross) {
        drawStroke(canvas, pen, {middle.x - half * 0.9, middle.y - half},
                   {middle.x + half * 0.9, middle.y + half}, spread, random);
      }
      return;
    }
    case Mark::kCircle: {
      const double across = size * random.uniform(0.75, 1.1);
      const double down = size * random.uniform(0.7, 1);
      const double start = random.uniform(0, 2 * std::numbers::pi);
      const double drift = random.uniform(-0.12, 0.12);
      std::vector<Point> path;
      constexpr int kSteps = 28;
      for (int i = 0; i <= kSteps + 2; ++i) {
        const double t = static_cast<double>(i) / kSteps;
        const double angle = start + 2 * std::numbers::pi * t;
        path.push_back({middle.x + across * (1 + drift * t) * std::cos(angle),
                        middle.y + down * (1 + drift * t) * std::sin(angle)});
      }
      canvas.polyline(path, pen.width, pen.ink);
      return;
    }
  }
}

void strikeOut(Canvas& canvas, const Pen& pen, Point centre, double size, Random& random) {
  for (const double offset : {-0.15, 0.15}) {
    const double y = centre.y + offset * size;
    drawStroke(canvas, pen, {centre.x - size, y}, {centre.x + size, y}, size * 0.08, random);
  }
}

void writeByHand(Canvas& canvas, const Pen& pen, Point baseline, double size, std::string_view text,
                 Random& random) {
  const Font& font = fonts().handwriting;
  const double slope = random.uniform(-0.02, 0.02);
  double x = baseline.x;
  for (const char character : text) {
    const double y = baseline.y + slope * (x - baseline.x) + size * 0.02 * random.normal();
    x = canvas.text(font, size, {x, y}, {&character, 1}, pen.ink);
  }
}

}
