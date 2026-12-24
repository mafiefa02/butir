#include "components.hpp"

#include <algorithm>
#include <numeric>

namespace butir::scanner {

namespace {

struct Run {
  int y;
  int first;
  int end;
};

class Groups {
 public:
  explicit Groups(std::size_t count) : parents_(count) {
    std::iota(parents_.begin(), parents_.end(), std::size_t{0});
  }
  std::size_t find(std::size_t i) {
    while (parents_[i] != i) {
      parents_[i] = parents_[parents_[i]];
      i = parents_[i];
    }
    return i;
  }
  void join(std::size_t a, std::size_t b) {
    a = find(a);
    b = find(b);
    parents_[std::max(a, b)] = std::min(a, b);
  }

 private:
  std::vector<std::size_t> parents_;
};

Raster<std::uint8_t> transpose(const Raster<std::uint8_t>& image) {
  constexpr int kTile = 32;
  Raster<std::uint8_t> result(image.height, image.width);
  for (int top = 0; top < image.height; top += kTile) {
    for (int left = 0; left < image.width; left += kTile) {
      for (int y = top; y < std::min(image.height, top + kTile); ++y) {
        const std::uint8_t* in = image.row(y);
        for (int x = left; x < std::min(image.width, left + kTile); ++x) result.at(y, x) = in[x];
      }
    }
  }
  return result;
}

// A path of ink moves down and at most one pixel sideways per row, so that a slightly
// tilted line still gives one long path. Its length and the number of its pixels that lie in
// a narrow stretch of their row share one number, so that rows can be handled as vectors.
constexpr std::uint32_t kThinStep = 1U << 16;

int lengthOf(std::uint32_t path) { return static_cast<int>(path % kThinStep); }
int thinOf(std::uint32_t path) { return static_cast<int>(path / kThinStep); }

// The best path that ends at each pixel of a row, from the paths of the row before.
void extendPaths(const std::uint8_t* ink, const std::uint8_t* thin, int width,
                 const std::uint32_t* before, std::uint32_t* now) {
  for (int x = 0; x < width; ++x) {
    const std::uint32_t best = std::max({before[x], before[x + 1], before[x + 2]});
    now[x + 1] = (best + 1 + thin[x] * kThinStep) * ink[x];
  }
}

// Bubbles that touch each other give long paths too, but those are often not thin.
constexpr double kThinShare = 0.75;

Raster<std::uint8_t> findVerticalRules(const Raster<std::uint8_t>& ink, int length,
                                       int thickness) {
  Raster<std::uint8_t> thin(ink.width, ink.height);
  for (int y = 0; y < ink.height; ++y) {
    const std::uint8_t* in = ink.row(y);
    for (int x = 0; x < ink.width;) {
      int end = x;
      while (end < ink.width && in[end] != 0) ++end;
      if (end - x <= thickness) std::fill(thin.row(y) + x, thin.row(y) + end, std::uint8_t{1});
      x = std::max(end, x + 1);
    }
  }
  const std::size_t stride = static_cast<std::size_t>(ink.width) + 2;
  Raster<std::uint32_t> above(ink.width, ink.height);
  std::vector<std::uint32_t> before(stride);
  std::vector<std::uint32_t> now(stride);
  for (int y = 0; y < ink.height; ++y) {
    extendPaths(ink.row(y), thin.row(y), ink.width, before.data(), now.data());
    std::copy_n(now.begin() + 1, ink.width, above.row(y));
    std::swap(before, now);
  }
  Raster<std::uint8_t> rules(ink.width, ink.height);
  std::fill(before.begin(), before.end(), 0U);
  for (int y = ink.height - 1; y >= 0; --y) {
    extendPaths(ink.row(y), thin.row(y), ink.width, before.data(), now.data());
    for (int x = 0; x < ink.width; ++x) {
      if (thin.at(x, y) == 0) continue;
      const std::uint32_t up = above.at(x, y);
      const std::uint32_t down = now[static_cast<std::size_t>(x) + 1];
      const int total = lengthOf(up) + lengthOf(down) - 1;
      if (total >= length && thinOf(up) + thinOf(down) - 1 >= kThinShare * total) rules.at(x, y) = 1;
    }
    std::swap(before, now);
  }
  return rules;
}

}

std::vector<Component> findComponents(const Raster<std::uint8_t>& ink) {
  std::vector<Run> runs;
  std::vector<std::size_t> rowStarts;
  for (int y = 0; y < ink.height; ++y) {
    rowStarts.push_back(runs.size());
    const std::uint8_t* in = ink.row(y);
    for (int x = 0; x < ink.width;) {
      if (in[x] == 0) {
        ++x;
        continue;
      }
      const int first = x;
      while (x < ink.width && in[x] != 0) ++x;
      runs.push_back({y, first, x});
    }
  }
  rowStarts.push_back(runs.size());

  Groups groups(runs.size());
  for (int y = 1; y < ink.height; ++y) {
    std::size_t above = rowStarts[static_cast<std::size_t>(y) - 1];
    std::size_t here = rowStarts[static_cast<std::size_t>(y)];
    const std::size_t aboveEnd = here;
    const std::size_t hereEnd = rowStarts[static_cast<std::size_t>(y) + 1];
    while (above < aboveEnd && here < hereEnd) {
      if (runs[above].first <= runs[here].end && runs[here].first <= runs[above].end) {
        groups.join(above, here);
      }
      if (runs[above].end < runs[here].end) {
        ++above;
      } else {
        ++here;
      }
    }
  }

  std::vector<Component> components;
  std::vector<std::size_t> indexOf(runs.size());
  for (std::size_t i = 0; i < runs.size(); ++i) {
    const Run& run = runs[i];
    const std::size_t root = groups.find(i);
    if (root == i) {
      indexOf[i] = components.size();
      components.push_back({{static_cast<double>(run.first), static_cast<double>(run.y),
                             static_cast<double>(run.end), run.y + 1.0}});
    }
    Component& component = components[indexOf[root]];
    component.box.left = std::min<double>(component.box.left, run.first);
    component.box.right = std::max<double>(component.box.right, run.end);
    component.box.bottom = run.y + 1.0;
  }
  return components;
}

RuleMaps findRules(const Raster<std::uint8_t>& ink, int length, int thickness) {
  return {transpose(findVerticalRules(transpose(ink), length, thickness)),
          findVerticalRules(ink, length, thickness)};
}

Raster<std::uint8_t> withoutRules(const Raster<std::uint8_t>& ink, const RuleMaps& rules) {
  Raster<std::uint8_t> result = ink;
  for (std::size_t i = 0; i < result.pixels.size(); ++i) {
    if (rules.horizontal.pixels[i] != 0 || rules.vertical.pixels[i] != 0) result.pixels[i] = 0;
  }
  return result;
}

}
