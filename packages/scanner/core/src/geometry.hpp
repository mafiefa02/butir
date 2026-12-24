#pragma once

#include "butir/layout.hpp"

#include <array>
#include <vector>

namespace butir::scanner {

// Left, top, right and bottom edges. The right and bottom edges are exclusive.
struct Rect {
  double left = 0;
  double top = 0;
  double right = 0;
  double bottom = 0;

  double width() const { return right - left; }
  double height() const { return bottom - top; }
  double centerX() const { return (left + right) / 2; }
  double centerY() const { return (top + bottom) / 2; }
  bool operator==(const Rect&) const = default;
};

struct Homography {
  std::array<double, 9> m{1, 0, 0, 0, 1, 0, 0, 0, 1};

  Point apply(Point p) const;
  Homography inverse() const;
  // Applies this map first, then `next`.
  Homography then(const Homography& next) const;
};

Point centerOf(const Box& box);

// The length of the printed top edge.
double widthOf(const Box& box);

bool isInside(const Box& box, Point p);

Homography translation(double x, double y);

double median(std::vector<double> values);

// Sizes of printed marks that differ by less than a third count as the same.
inline bool similar(double a, double b) { return a < b * 1.3 && b < a * 1.3; }

}
