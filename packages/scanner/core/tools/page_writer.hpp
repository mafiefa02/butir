#pragma once

#include "canvas.hpp"
#include "random.hpp"

#include <string>
#include <string_view>

namespace butir::tools {

inline constexpr double kPixelsPerMm = 200 / 25.4;

constexpr double mm(double length) { return length * kPixelsPerMm; }
constexpr double points(double size) { return mm(size * 25.4 / 72); }

struct Typeface {
  const Font* regular;
  const Font* bold;
};

enum class Leader { kDots, kLine };

// Everything that the printed parts of one page share.
class PageWriter {
 public:
  // Picks the paper, the printer's ink, the typeface and the margins.
  explicit PageWriter(Random& random);

  void write(Point baseline, std::string_view text);
  void writeBold(Point baseline, std::string_view text);
  void writeCentred(double centreX, double baseline, std::string_view text, const Font& font, double size);
  // Wraps made-up sentences between left and right, and returns the next free baseline.
  double writeParagraph(double left, double right, double baseline, int lines);
  void drawLeader(Leader leader, double left, double right, double baseline);
  // A school heading, a title or both. Returns the y below it.
  double writeHeading(double top, std::string_view title);
  // Numbered lines to write essay answers on, down to `bottom`.
  void writeEssay(double top, double bottom);

  double width() const { return image.width; }
  double height() const { return image.height; }
  double textWidth(std::string_view text) const { return typeface.regular->textWidth(text, textSize); }
  double capHeight() const { return typeface.regular->capHeight(textSize); }

  Random& random;
  ColorImage image;
  Canvas canvas;
  Typeface typeface;
  Ink ink;
  double textSize;
  double left;
  double right;
};

std::string makeSentence(Random& random, int words);
std::string makeName(Random& random);
std::string makeDate(Random& random);

}
