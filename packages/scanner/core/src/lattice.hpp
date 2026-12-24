#pragma once

#include "components.hpp"
#include "geometry.hpp"

#include <vector>

namespace butir::scanner {

// A printed shape about the size of a letter, bubble or square. Ink inside a bubble
// belongs to the bubble.
struct Mark {
  Rect box;
  bool enclosesInk = false;

  double size() const;
};

std::vector<Mark> findMarks(const std::vector<Component>& components, double largest);

// Four marks at the corners of a small parallelogram, as indexes into the marks.
struct Tile {
  int topLeft;
  int topRight;
  int bottomLeft;
  int bottomRight;
};

// Marks that repeat with equal steps along two directions. Text rarely does.
struct Lattice {
  std::vector<int> marks;
  std::vector<Tile> tiles;
};

// The largest lattice comes first.
std::vector<Lattice> findLattices(const std::vector<Mark>& marks);

// Marks that belong on one level row, or on one upright column.
struct Chain {
  std::vector<Point> points;
  bool level;
};

// The map from the photo to a frame where rows of marks are level and columns upright.
// Which side is up stays unknown.
Homography straighten(const std::vector<Mark>& marks, const std::vector<Lattice>& lattices,
                      int width, int height);

// The same from chains that are already known.
Homography straighten(std::vector<Chain> known, int width, int height);

}
