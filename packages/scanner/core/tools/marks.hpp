#pragma once

#include "canvas.hpp"
#include "random.hpp"

#include <string_view>

namespace butir::tools {

struct Pen {
  Ink ink;
  double width;
};

enum class Mark { kShade, kCross, kSlash, kCircle };

Pen choosePen(Random& random);

// Marks the printed option at `centre`. `size` is the height of its bubble, square or
// letter. The mark is as imprecise as a student's.
void drawMark(Canvas& canvas, const Pen& pen, Mark mark, Point centre, double size, Random& random);

// Two strokes through a mark that the student takes back.
void strikeOut(Canvas& canvas, const Pen& pen, Point centre, double size, Random& random);

void writeByHand(Canvas& canvas, const Pen& pen, Point baseline, double size, std::string_view text,
                 Random& random);

}
