#include "draw_layout.hpp"

#include "canvas.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

namespace butir::tools {

namespace {

using scanner::Box;

constexpr std::array kQuestionColors{Color{0, 92, 230}, Color{214, 0, 120}};
constexpr Color kFieldColor{0, 140, 60};
constexpr Color kGridColor{225, 105, 0};
constexpr Color kWhite{255, 255, 255};

Color colorOf(Verdict verdict) {
  switch (verdict) {
    case Verdict::kFound: return {0, 120, 60};
    case Verdict::kUnsure: return {190, 95, 0};
    case Verdict::kNotFound: return {175, 25, 30};
  }
  return {0, 0, 0};
}

Point centreOf(const Box& box) {
  Point sum{0, 0};
  for (const Point corner : box.corners) sum = {sum.x + corner.x / 4, sum.y + corner.y / 4};
  return sum;
}

double sideOf(const Box& box) {
  return std::hypot(box.corners[1].x - box.corners[0].x, box.corners[1].y - box.corners[0].y);
}

class Drawing {
 public:
  Drawing(ColorImage& image, bool dashed)
      : canvas_{image}, dashed_{dashed}, lineWidth_{std::max(1.5, std::min(image.width, image.height) / 900.0)} {}

  void outline(const Box& box, Color color) {
    for (std::size_t i = 0; i < 4; ++i) side(box.corners[i], box.corners[(i + 1) % 4], color);
    // A dot marks the printed top left, so that a turned sheet is easy to check.
    canvas_.strokeCircle(box.corners[0], lineWidth_, 2 * lineWidth_, {.color = color});
  }

  // Text on a white patch, centred on `centre`.
  void label(Point centre, std::string_view text, double size, Color color) {
    const Font& font = fonts().sansBold;
    const double width = font.textWidth(text, size);
    const double height = font.capHeight(size);
    const double pad = size * 0.12;
    canvas_.fillRect({centre.x - width / 2 - pad, centre.y - height / 2 - pad},
                     {centre.x + width / 2 + pad, centre.y + height / 2 + pad}, {.color = kWhite, .opacity = 0.85});
    canvas_.text(font, size, {centre.x - width / 2, centre.y + height / 2}, text, {.color = color});
  }

 private:
  void side(Point from, Point to, Color color) {
    const double length = std::hypot(to.x - from.x, to.y - from.y);
    const int dashes = dashed_ ? std::max(2, static_cast<int>(length / (7 * lineWidth_))) : 1;
    const double drawn = dashed_ ? 0.55 : 1;
    for (int i = 0; i < dashes; ++i) {
      const auto at = [&](double t) -> Point { return {std::lerp(from.x, to.x, t), std::lerp(from.y, to.y, t)}; };
      canvas_.line(at(static_cast<double>(i) / dashes), at((i + drawn) / dashes), lineWidth_, {.color = color});
    }
  }

  Canvas canvas_;
  bool dashed_;
  double lineWidth_;
};

void drawQuestion(Drawing& drawing, const scanner::Question& question, Color color) {
  if (question.options.empty()) return;
  for (std::size_t i = 0; i < question.options.size(); ++i) {
    const Box& box = question.options[i];
    drawing.outline(box, color);
    const char letter = static_cast<char>('A' + i);
    // Below the printed bottom right corner, where it does not hide the printed letter.
    drawing.label(box.corners[2], {&letter, 1}, std::max(11.0, sideOf(box) * 0.36), color);
  }
  // The number goes after the last option, so that the printed number stays visible.
  const Box& last = question.options.back();
  const Point centre = centreOf(last);
  const Point along{last.corners[1].x - last.corners[0].x, last.corners[1].y - last.corners[0].y};
  drawing.label({centre.x + along.x, centre.y + along.y}, std::to_string(question.number),
                std::max(15.0, sideOf(last) * 0.62), color);
}

std::string counted(std::size_t count, const char* one, const char* many) {
  return std::to_string(count) + " " + (count == 1 ? one : many);
}

std::string summarize(const scanner::Layout& layout) {
  std::set<std::size_t> optionCounts;
  for (const auto& question : layout.questions) optionCounts.insert(question.options.size());
  std::string options;
  for (const std::size_t count : optionCounts) options += (options.empty() ? "" : " or ") + std::to_string(count);

  std::string text = counted(layout.questions.size(), "question", "questions");
  if (!options.empty()) text += " with " + options + " options";
  text += ", " + counted(layout.writingFields.size(), "writing field", "writing fields");
  for (const auto& grid : layout.numberGrids) {
    text += ", a number grid with " + counted(grid.columns.size(), "column", "columns");
  }
  return text;
}

}

scanner::Layout layoutOf(const scanner::LayoutDetection& detection) {
  if (const auto* found = std::get_if<scanner::LayoutFound>(&detection)) return found->layout;
  if (const auto* unsure = std::get_if<scanner::LayoutUnsure>(&detection)) return unsure->guess;
  return {};
}

Banner describeDetection(const scanner::LayoutDetection& detection) {
  if (const auto* found = std::get_if<scanner::LayoutFound>(&detection)) {
    return {Verdict::kFound, {"FOUND: " + summarize(found->layout)}};
  }
  if (const auto* unsure = std::get_if<scanner::LayoutUnsure>(&detection)) {
    Banner banner{Verdict::kUnsure, {"NOT SURE: " + summarize(unsure->guess)}};
    for (const scanner::Doubt doubt : unsure->doubts) banner.lines.push_back("- " + std::string{describe(doubt)});
    return banner;
  }
  const scanner::NoLayoutReason reason = std::get<scanner::LayoutNotFound>(detection).reason;
  return {Verdict::kNotFound, {"NOT FOUND: " + std::string{describe(reason)}}};
}

ColorImage drawLayout(const ColorImage& photo, const scanner::Layout& layout, const Banner& banner) {
  ColorImage picture = photo;
  Drawing drawing{picture, banner.verdict == Verdict::kUnsure};
  for (const auto& field : layout.writingFields) drawing.outline(field.area, kFieldColor);
  for (const auto& grid : layout.numberGrids) {
    for (const auto& column : grid.columns) {
      for (std::size_t digit = 0; digit < column.size(); ++digit) {
        drawing.outline(column[digit], kGridColor);
        drawing.label(column[digit].corners[2], std::to_string(digit), std::max(11.0, sideOf(column[digit]) * 0.36),
                      kGridColor);
      }
    }
  }
  for (std::size_t i = 0; i < layout.questions.size(); ++i) {
    drawQuestion(drawing, layout.questions[i], kQuestionColors[i % kQuestionColors.size()]);
  }

  const Font& font = fonts().sansBold;
  double size = photo.width / 38.0;
  double widest = 0;
  for (const std::string& line : banner.lines) widest = std::max(widest, font.textWidth(line, size));
  size *= std::min(1.0, photo.width * 0.96 / std::max(widest, 1.0));
  const int bannerHeight = static_cast<int>(size * (0.8 + 1.3 * static_cast<double>(banner.lines.size())));
  ColorImage result{photo.width, photo.height + bannerHeight, colorOf(banner.verdict)};
  std::ranges::copy(picture.pixels, result.at(0, bannerHeight));
  Canvas canvas{result};
  double baseline = size * 1.3;
  for (const std::string& line : banner.lines) {
    canvas.text(font, size, {photo.width * 0.02, baseline}, line, {.color = kWhite});
    baseline += size * 1.3;
  }
  return result;
}

}
