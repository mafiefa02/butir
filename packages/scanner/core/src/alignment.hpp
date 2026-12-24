#pragma once

#include "butir/reading.hpp"
#include "geometry.hpp"

#include <array>
#include <vector>

namespace butir::scanner {

// The same printed mark on the saved sheet and on the page in the photo.
struct MarkPair {
  Point saved;
  Point page;
};

// Takes a position on the saved sheet to the page. It bends, because paper does.
class SheetMap {
 public:
  static constexpr std::size_t kTerms = 10;
  using Terms = std::array<double, kTerms>;

  SheetMap() = default;
  SheetMap(Point middle, double reach, const Terms& x, const Terms& y)
      : middle_(middle), reach_(reach), x_(x), y_(y) {}

  // Follows the paper more closely where these marks are.
  void follow(std::vector<MarkPair> pairs);

  Point apply(Point saved) const;
  // The boxes keep their shape, because the paper bends little within one of them.
  Box apply(const Box& saved) const;
  Point applyRough(Point saved) const;

 private:
  Point correction(Point saved) const;

  Point middle_{0, 0};
  double reach_ = 1;
  Terms x_{};
  Terms y_{};
  std::vector<MarkPair> pairs_;
};

struct Alignment {
  SheetMap map;
  // How many quarter turns clockwise put the page upright.
  int turns = 0;
  // How many saved marks the page has too, and how many of them are not options or digits,
  // which look alike in every row.
  int found = 0;
  int textFound = 0;
  // The same for the best other way to lay the saved sheet over the page.
  int rivalFound = 0;
  int rivalTextFound = 0;

  int score() const { return found + 2 * textFound; }
  int rivalScore() const { return rivalFound + 2 * rivalTextFound; }
};

// `page` has the marks of a flattened page of the given size, whichever side is up.
Alignment alignSheet(const SavedLayout& saved, const std::vector<PrintedMark>& page, double width,
                     double height);

}
