#pragma once

#include "butir/layout.hpp"
#include "font.hpp"
#include "image.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace butir::tools {

using scanner::Point;

struct Fonts {
  Font serif;
  Font serifBold;
  Font sans;
  Font sansBold;
  Font carlito;
  Font handwriting;
};

const Fonts& fonts();

struct Ink {
  Color color;
  double opacity = 1;
  // How uneven the ink is, from 0 for print to 1 for a soft pencil.
  double grain = 0;
};

// Draws smooth shapes onto an image. Parts outside the image are skipped.
class Canvas {
 public:
  explicit Canvas(ColorImage& image) : image_{image} {}

  void fillRect(Point topLeft, Point bottomRight, Ink ink);
  void strokeRect(Point topLeft, Point bottomRight, double width, Ink ink);
  void strokeCircle(Point centre, double radius, double width, Ink ink);
  void line(Point from, Point to, double width, Ink ink);
  // A stroke that crosses itself is not darker there.
  void polyline(std::span<const Point> points, double width, Ink ink);
  // Draws with the start of the baseline at `start` and returns where the text ends.
  double text(const Font& font, double size, Point start, std::string_view text, Ink ink);

 private:
  template <typename Coverage>
  void paint(double left, double top, double right, double bottom, Ink ink, Coverage coverage);
  void blend(int x, int y, double coverage, Ink ink);

  ColorImage& image_;
};

}
