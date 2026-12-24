#include "geometry.hpp"

#include <algorithm>
#include <cmath>

namespace butir::scanner {

Point Homography::apply(Point p) const {
  const double w = m[6] * p.x + m[7] * p.y + m[8];
  return {(m[0] * p.x + m[1] * p.y + m[2]) / w, (m[3] * p.x + m[4] * p.y + m[5]) / w};
}

// The scale of a homography does not matter, so the adjugate is enough.
Homography Homography::inverse() const {
  return {{m[4] * m[8] - m[5] * m[7], m[2] * m[7] - m[1] * m[8], m[1] * m[5] - m[2] * m[4],
           m[5] * m[6] - m[3] * m[8], m[0] * m[8] - m[2] * m[6], m[2] * m[3] - m[0] * m[5],
           m[3] * m[7] - m[4] * m[6], m[1] * m[6] - m[0] * m[7], m[0] * m[4] - m[1] * m[3]}};
}

Homography Homography::then(const Homography& next) const {
  Homography result;
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) {
      double sum = 0;
      for (int k = 0; k < 3; ++k) sum += next.m[r * 3 + k] * m[k * 3 + c];
      result.m[r * 3 + c] = sum;
    }
  }
  return result;
}

Point centerOf(const Box& box) {
  const auto& c = box.corners;
  return {(c[0].x + c[1].x + c[2].x + c[3].x) / 4, (c[0].y + c[1].y + c[2].y + c[3].y) / 4};
}

double widthOf(const Box& box) {
  return std::hypot(box.corners[1].x - box.corners[0].x, box.corners[1].y - box.corners[0].y);
}

bool isInside(const Box& box, Point p) {
  double sign = 0;
  for (std::size_t i = 0; i < 4; ++i) {
    const Point a = box.corners[i];
    const Point b = box.corners[(i + 1) % 4];
    const double side = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
    if (side * sign < 0) return false;
    sign = side;
  }
  return true;
}

Homography translation(double x, double y) { return {{1, 0, x, 0, 1, y, 0, 0, 1}}; }

double median(std::vector<double> values) {
  if (values.empty()) return 0;
  const auto middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
  std::nth_element(values.begin(), middle, values.end());
  return *middle;
}

}
