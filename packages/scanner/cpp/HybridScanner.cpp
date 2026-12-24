#include "HybridScanner.hpp"

#include "butir/layout.hpp"
#include "butir/scanner.hpp"
#include "photo_file.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <vector>

namespace margelo::nitro::butirscanner {

namespace {

namespace core = butir::scanner;

using Detection = std::variant<LayoutFound, LayoutUnsure, LayoutNotFound>;

template <typename Item, typename Convert>
auto convertEach(const std::vector<Item>& items, Convert convert) {
  std::vector<decltype(convert(items.front()))> converted;
  converted.reserve(items.size());
  std::ranges::transform(items, std::back_inserter(converted), convert);
  return converted;
}

Point toPoint(const core::Point& point) { return Point{point.x, point.y}; }

Box toBox(const core::Box& box) {
  const auto& [topLeft, topRight, bottomRight, bottomLeft] = box.corners;
  return Box{toPoint(topLeft), toPoint(topRight), toPoint(bottomRight), toPoint(bottomLeft)};
}

Layout toLayout(const core::Layout& layout) {
  return Layout{
      convertEach(layout.questions,
                  [](const core::Question& question) {
                    return Question{static_cast<double>(question.number), convertEach(question.options, toBox)};
                  }),
      convertEach(layout.writingFields,
                  [](const core::WritingField& field) { return WritingField{toBox(field.area)}; }),
      convertEach(layout.numberGrids,
                  [](const core::NumberGrid& grid) {
                    return NumberGrid{convertEach(grid.columns, [](const auto& digits) {
                      std::vector<Box> boxes;
                      boxes.reserve(digits.size());
                      std::ranges::transform(digits, std::back_inserter(boxes), toBox);
                      return boxes;
                    })};
                  }),
  };
}

// The switches have no default, so that the compiler reports a value that the core adds.
Doubt toDoubt(core::Doubt doubt) {
  switch (doubt) {
    case core::Doubt::kAnswersMayBeCutOff: return Doubt::ANSWERS_MAY_BE_CUT_OFF;
    case core::Doubt::kOptionLettersUnclear: return Doubt::OPTION_LETTERS_UNCLEAR;
    case core::Doubt::kQuestionNumbersUnclear: return Doubt::QUESTION_NUMBERS_UNCLEAR;
    case core::Doubt::kSomeMarksNotFound: return Doubt::SOME_MARKS_NOT_FOUND;
    case core::Doubt::kSomeOptionsLeftOut: return Doubt::SOME_OPTIONS_LEFT_OUT;
    case core::Doubt::kNumberGridUnclear: return Doubt::NUMBER_GRID_UNCLEAR;
    case core::Doubt::kNoIdentityFields: return Doubt::NO_IDENTITY_FIELDS;
  }
  throw std::logic_error("The core sent an unknown doubt");
}

NoLayoutReason toReason(core::NoLayoutReason reason) {
  switch (reason) {
    case core::NoLayoutReason::kPhotoTooSmall: return NoLayoutReason::PHOTO_TOO_SMALL;
    case core::NoLayoutReason::kPhotoUnclear: return NoLayoutReason::PHOTO_UNCLEAR;
    case core::NoLayoutReason::kNoAnswerGrid: return NoLayoutReason::NO_ANSWER_GRID;
  }
  throw std::logic_error("The core sent an unknown reason");
}

struct ToDetection {
  Detection operator()(const core::LayoutFound& found) const { return LayoutFound{toLayout(found.layout)}; }
  Detection operator()(const core::LayoutUnsure& unsure) const {
    return LayoutUnsure{toLayout(unsure.guess), convertEach(unsure.doubts, toDoubt)};
  }
  Detection operator()(const core::LayoutNotFound& notFound) const {
    return LayoutNotFound{toReason(notFound.reason)};
  }
};

struct GrayPhoto {
  int width;
  int height;
  std::vector<std::uint8_t> pixels;

  core::GrayImageView view() const { return {pixels.data(), width, height, width}; }
};

GrayPhoto readGrayPhoto(const std::string& path) {
  const butir::bridge::Pixels color = butir::bridge::decodePhoto(butir::bridge::readFile(path));
  GrayPhoto gray{color.width, color.height, std::vector<std::uint8_t>(color.values.size() / 3)};
  for (std::size_t i = 0; i < gray.pixels.size(); ++i) {
    gray.pixels[i] = butir::bridge::grayOf(&color.values[3 * i]);
  }
  return gray;
}

}

std::string HybridScanner::getCoreVersion() { return std::string{core::coreVersion()}; }

std::shared_ptr<Promise<Detection>> HybridScanner::detectLayout(const std::string& photoPath) {
  return Promise<Detection>::async([photoPath] {
    return std::visit(ToDetection{}, core::detectLayout(readGrayPhoto(photoPath).view()));
  });
}

}
