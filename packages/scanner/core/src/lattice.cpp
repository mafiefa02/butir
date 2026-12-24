#include "lattice.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <utility>

namespace butir::scanner {

namespace {

constexpr double kSmallestMark = 6;
constexpr double kMostLopsidedMark = 3;
constexpr std::size_t kMostMarks = 8000;
// The widths and heights of two neighbours may differ by this factor.
constexpr double kSizeTolerance = 1.45;
// Steps between neighbours, in mark sizes, and how far they may lean, as a slope.
constexpr double kLongestStep = 9;
constexpr double kSteepestLean = 0.36;
// Opposite sides of a tile may differ by this share of their length.
constexpr double kTileTolerance = 0.12;
// Steps along one row or column may differ by this share.
constexpr double kEvenStep = 0.3;
// No corner of the photo may reach the horizon, where the sum of two terms is 1.
constexpr double kSteepestTilt = 0.4;
constexpr std::size_t kFewestLatticeMarks = 6;

bool similarSize(const Mark& a, const Mark& b) {
  const auto close = [](double x, double y) {
    return x < y * kSizeTolerance && y < x * kSizeTolerance;
  };
  return close(a.size(), b.size()) &&
         (close(a.box.height(), b.box.height()) || close(a.box.width(), b.box.width()));
}

// The nearest similar mark to the right and below, or -1.
struct Neighbours {
  std::vector<int> right;
  std::vector<int> below;
};

Neighbours findNeighbours(const std::vector<Mark>& marks) {
  std::vector<int> order(marks.size());
  std::iota(order.begin(), order.end(), 0);
  std::sort(order.begin(), order.end(), [&](int a, int b) {
    return marks[static_cast<std::size_t>(a)].box.centerX() <
           marks[static_cast<std::size_t>(b)].box.centerX();
  });
  Neighbours result{std::vector<int>(marks.size(), -1), std::vector<int>(marks.size(), -1)};
  for (std::size_t i = 0; i < order.size(); ++i) {
    const Mark& from = marks[static_cast<std::size_t>(order[i])];
    const double reach = from.size() * kLongestStep;
    double nearestRight = reach;
    double nearestBelow = reach;
    const auto consider = [&](int candidate) {
      const Mark& to = marks[static_cast<std::size_t>(candidate)];
      const double dx = to.box.centerX() - from.box.centerX();
      const double dy = to.box.centerY() - from.box.centerY();
      if (dx > 0 && dx < nearestRight && std::abs(dy) < dx * kSteepestLean &&
          similarSize(from, to)) {
        nearestRight = dx;
        result.right[static_cast<std::size_t>(order[i])] = candidate;
      }
      if (dy > 0 && dy < nearestBelow && std::abs(dx) < dy * kSteepestLean &&
          similarSize(from, to)) {
        nearestBelow = dy;
        result.below[static_cast<std::size_t>(order[i])] = candidate;
      }
    };
    const auto within = [&](int candidate, double distance) {
      return std::abs(marks[static_cast<std::size_t>(candidate)].box.centerX() -
                      from.box.centerX()) < distance;
    };
    for (std::size_t j = i + 1; j < order.size() && within(order[j], reach); ++j) {
      consider(order[j]);
    }
    for (std::size_t j = i; j-- > 0 && within(order[j], reach * kSteepestLean);) {
      consider(order[j]);
    }
  }
  return result;
}

std::vector<Tile> findTiles(const std::vector<Mark>& marks) {
  const Neighbours next = findNeighbours(marks);
  std::vector<Tile> tiles;
  for (std::size_t i = 0; i < marks.size(); ++i) {
    const int right = next.right[i];
    const int below = next.below[i];
    if (right < 0 || below < 0) continue;
    const int corner = next.right[static_cast<std::size_t>(below)];
    if (corner < 0 || corner != next.below[static_cast<std::size_t>(right)]) continue;
    const Rect& a = marks[i].box;
    const Rect& b = marks[static_cast<std::size_t>(right)].box;
    const Rect& c = marks[static_cast<std::size_t>(below)].box;
    const Rect& d = marks[static_cast<std::size_t>(corner)].box;
    const double offsetX = (b.centerX() - a.centerX()) - (d.centerX() - c.centerX());
    const double offsetY = (b.centerY() - a.centerY()) - (d.centerY() - c.centerY());
    const double across = std::hypot(b.centerX() - a.centerX(), b.centerY() - a.centerY());
    const double down = std::hypot(c.centerX() - a.centerX(), c.centerY() - a.centerY());
    if (std::hypot(offsetX, offsetY) > kTileTolerance * std::min(across, down) + 1) continue;
    tiles.push_back({static_cast<int>(i), right, below, corner});
  }
  return tiles;
}

int findRoot(std::vector<int>& parents, int i) {
  while (parents[static_cast<std::size_t>(i)] != i) {
    int& parent = parents[static_cast<std::size_t>(i)];
    parent = parents[static_cast<std::size_t>(parent)];
    i = parent;
  }
  return i;
}

// The four numbers of the homography that change angles: two shears, two vanishing terms.
using Tilt = std::array<double, 4>;

Homography fromTilt(const Tilt& t) { return {{1, t[0], 0, t[1], 1, 0, t[2], t[3], 1}}; }

std::vector<Chain> findChains(const std::vector<Mark>& marks, const std::vector<Lattice>& lattices) {
  std::vector<Chain> chains;
  for (const Lattice& lattice : lattices) {
    std::map<int, int> right;
    std::map<int, int> below;
    for (const Tile& tile : lattice.tiles) {
      right[tile.topLeft] = tile.topRight;
      right[tile.bottomLeft] = tile.bottomRight;
      below[tile.topLeft] = tile.bottomLeft;
      below[tile.topRight] = tile.bottomRight;
    }
    for (const bool level : {true, false}) {
      const std::map<int, int>& next = level ? right : below;
      std::map<int, bool> hasPrevious;
      for (const auto& [from, to] : next) hasPrevious[to] = true;
      for (const auto& [start, second] : next) {
        if (hasPrevious.count(start) != 0) continue;
        Chain chain{{}, level};
        double step = 0;
        for (int at = start;;) {
          const Rect& box = marks[static_cast<std::size_t>(at)].box;
          const Point point{box.centerX(), box.centerY()};
          if (!chain.points.empty()) {
            const Point last = chain.points.back();
            const double length = std::hypot(point.x - last.x, point.y - last.y);
            if (step > 0 && std::abs(length - step) > kEvenStep * step) {
              // A step of another length leads into the next block, maybe to another row.
              if (chain.points.size() >= 3) chains.push_back(chain);
              chain.points.assign(1, last);
              if (length > step) chain.points.clear();
            }
            step = chain.points.empty() ? 0 : length;
          }
          chain.points.push_back(point);
          const auto found = next.find(at);
          if (found == next.end()) break;
          at = found->second;
        }
        if (chain.points.size() >= 3) chains.push_back(std::move(chain));
      }
    }
  }
  return chains;
}

std::vector<double> chainErrors(const std::vector<Chain>& chains, const Tilt& tilt) {
  const Homography map = fromTilt(tilt);
  std::vector<double> errors;
  for (const Chain& chain : chains) {
    const std::size_t start = errors.size();
    double mean = 0;
    for (const Point& point : chain.points) {
      const Point moved = map.apply(point);
      errors.push_back(chain.level ? moved.y : moved.x);
      mean += errors.back();
    }
    mean /= static_cast<double>(chain.points.size());
    for (std::size_t i = start; i < errors.size(); ++i) errors[i] -= mean;
  }
  return errors;
}

bool solve(std::array<std::array<double, 5>, 4>& system, Tilt& result) {
  for (std::size_t column = 0; column < 4; ++column) {
    std::size_t pivot = column;
    for (std::size_t row = column; row < 4; ++row) {
      if (std::abs(system[row][column]) > std::abs(system[pivot][column])) pivot = row;
    }
    if (std::abs(system[pivot][column]) < 1e-12) return false;
    std::swap(system[pivot], system[column]);
    for (std::size_t row = 0; row < 4; ++row) {
      if (row == column) continue;
      const double factor = system[row][column] / system[column][column];
      for (std::size_t k = column; k < 5; ++k) system[row][k] -= factor * system[column][k];
    }
  }
  for (std::size_t i = 0; i < 4; ++i) result[i] = system[i][4] / system[i][i];
  return true;
}

// Repeated least squares. Unless the chains are known, those that do not fit, such as text,
// lose their weight.
Tilt fitTilt(const std::vector<Chain>& chains, bool areKnown) {
  constexpr int kRounds = 12;
  constexpr double kStep = 1e-4;
  Tilt tilt{};
  for (int round = 0; round < kRounds; ++round) {
    const std::vector<double> errors = chainErrors(chains, tilt);
    std::array<std::vector<double>, 4> slopes;
    for (std::size_t k = 0; k < 4; ++k) {
      Tilt moved = tilt;
      moved[k] += kStep;
      slopes[k] = chainErrors(chains, moved);
      for (std::size_t i = 0; i < errors.size(); ++i) {
        slopes[k][i] = (slopes[k][i] - errors[i]) / kStep;
      }
    }
    std::vector<double> sizes(errors.size());
    std::transform(errors.begin(), errors.end(), sizes.begin(),
                   [](double error) { return std::abs(error); });
    const double typical = std::max(1e-4, 2 * median(sizes));
    std::array<std::array<double, 5>, 4> system{};
    for (std::size_t i = 0; i < errors.size(); ++i) {
      const double ratio = errors[i] / typical;
      const double weight = areKnown ? 1 : 1 / ((1 + ratio * ratio) * (1 + ratio * ratio));
      for (std::size_t a = 0; a < 4; ++a) {
        for (std::size_t b = 0; b < 4; ++b) system[a][b] += weight * slopes[a][i] * slopes[b][i];
        system[a][4] -= weight * slopes[a][i] * errors[i];
      }
    }
    // A short lattice says little about the vanishing terms. This keeps them near zero then.
    for (std::size_t a = 0; a < 4; ++a) {
      const double pull = (a < 2 ? 1e-6 : 1e-4) * static_cast<double>(errors.size());
      system[a][a] += pull * 1e-2;
      system[a][4] -= pull * 1e-2 * tilt[a];
    }
    Tilt change{};
    if (!solve(system, change)) break;
    for (std::size_t k = 0; k < 4; ++k) tilt[k] = std::clamp(tilt[k] + change[k], -kSteepestTilt, kSteepestTilt);
  }
  return tilt;
}

Homography straighten(std::vector<Chain> chains, bool areKnown, int width, int height) {
  const double half = std::max(width, height) / 2.0;
  const Homography toUnit = translation(-width / 2.0, -height / 2.0)
                                .then({{1 / half, 0, 0, 0, 1 / half, 0, 0, 0, 1}});
  for (Chain& chain : chains) {
    for (Point& point : chain.points) point = toUnit.apply(point);
  }
  return toUnit.then(fromTilt(fitTilt(chains, areKnown)))
      .then({{half, 0, 0, 0, half, 0, 0, 0, 1}});
}

}

double Mark::size() const { return std::max(box.width(), box.height()); }

std::vector<Mark> findMarks(const std::vector<Component>& components, double largest) {
  std::vector<Mark> marks;
  for (const Component& component : components) {
    const double width = component.box.width();
    const double height = component.box.height();
    if (std::max(width, height) < kSmallestMark || std::max(width, height) > largest) continue;
    if (width > height * kMostLopsidedMark || height > width * kMostLopsidedMark) continue;
    marks.push_back({component.box, false});
  }
  if (marks.size() > kMostMarks) return {};

  std::sort(marks.begin(), marks.end(),
            [](const Mark& a, const Mark& b) { return a.box.left < b.box.left; });
  std::vector<bool> inside(marks.size(), false);
  for (std::size_t i = 0; i < marks.size(); ++i) {
    const Rect& outer = marks[i].box;
    for (std::size_t j = i + 1; j < marks.size() && marks[j].box.left < outer.right; ++j) {
      const Rect& inner = marks[j].box;
      if (inner.right <= outer.right && inner.top >= outer.top && inner.bottom <= outer.bottom) {
        inside[j] = true;
        marks[i].enclosesInk = true;
      }
    }
  }
  std::vector<Mark> outermost;
  for (std::size_t i = 0; i < marks.size(); ++i) {
    if (!inside[i]) outermost.push_back(marks[i]);
  }
  return outermost;
}

std::vector<Lattice> findLattices(const std::vector<Mark>& marks) {
  const std::vector<Tile> tiles = findTiles(marks);
  std::vector<int> parents(marks.size());
  std::iota(parents.begin(), parents.end(), 0);
  for (const Tile& tile : tiles) {
    for (const int other : {tile.topRight, tile.bottomLeft, tile.bottomRight}) {
      parents[static_cast<std::size_t>(findRoot(parents, other))] =
          findRoot(parents, tile.topLeft);
    }
  }
  std::map<int, Lattice> byRoot;
  for (const Tile& tile : tiles) byRoot[findRoot(parents, tile.topLeft)].tiles.push_back(tile);
  for (std::size_t i = 0; i < marks.size(); ++i) {
    const auto found = byRoot.find(findRoot(parents, static_cast<int>(i)));
    if (found != byRoot.end()) found->second.marks.push_back(static_cast<int>(i));
  }
  std::vector<Lattice> lattices;
  for (auto& [root, lattice] : byRoot) {
    if (lattice.marks.size() >= kFewestLatticeMarks) lattices.push_back(std::move(lattice));
  }
  std::stable_sort(lattices.begin(), lattices.end(), [](const Lattice& a, const Lattice& b) {
    return a.marks.size() > b.marks.size();
  });
  return lattices;
}

Homography straighten(const std::vector<Mark>& marks, const std::vector<Lattice>& lattices,
                      int width, int height) {
  return straighten(findChains(marks, lattices), false, width, height);
}

Homography straighten(std::vector<Chain> known, int width, int height) {
  return straighten(std::move(known), true, width, height);
}

}
