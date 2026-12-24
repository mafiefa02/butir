#include "butir/layout.hpp"

#include "blocks.hpp"
#include "fields.hpp"
#include "geometry.hpp"
#include "grids.hpp"
#include "image.hpp"
#include "leftovers.hpp"
#include "numbering.hpp"
#include "page.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace butir::scanner {

namespace {

constexpr int kWorkingLongSide = 2000;
constexpr int kSmallestSide = 400;
// Letters in line without numbers beside them are text, not answers.
constexpr double kFewestNumbers = 0.25;
// The flattened sheet may be this much larger than the photo.
constexpr double kLargestGrowth = 1.5;
// Less ink than this, compared with a printed mark, is dirt or part of a pen stroke.
constexpr double kBlankPaper = 0.4;
// How far right of a block to look for the numbers of another one, in option steps.
constexpr double kNextBlockReach = 6;

// The sheet redrawn upright and flat, with the map back to the photo.
struct UprightSheet {
  Page page;
  Homography toPhoto;
  std::vector<Block> blocks;
  std::vector<DigitGrid> digitGrids;
};

// Digits would only confuse the search for option letters.
void removeMarks(Page& page, const std::vector<DigitGrid>& grids) {
  for (const DigitGrid& grid : grids) {
    // The boxes to write the digits in stand right above the grid.
    const Rect area = grid.area();
    const double boxes = (area.bottom - area.top) * 0.2;
    std::erase_if(page.marks, [&](const Mark& mark) {
      return mark.box.centerX() > area.left && mark.box.centerX() < area.right &&
             mark.box.centerY() > area.top - boxes && mark.box.centerY() < area.bottom;
    });
  }
  page.lattices = findLattices(page.marks);
}

UprightSheet findUprightSheet(const InkImage& image, const Homography& photoToPage) {
  const Page photoPage = readPage(image.darkness, image.threshold());
  const int width = image.darkness.width;
  const int height = image.darkness.height;
  Homography straight = straighten(photoPage.marks, photoPage.lattices, width, height);
  // Makes room for the corners of the photo, which move apart when the sheet is flattened.
  Rect area{0, 0, 0, 0};
  for (const Point corner : {Point{0, 0}, Point{width + 0.0, 0}, Point{0, height + 0.0},
                             Point{width + 0.0, height + 0.0}}) {
    const Point moved = straight.apply(corner);
    area.left = std::min(area.left, std::max(moved.x, -kLargestGrowth * width / 2));
    area.right = std::max(area.right, std::min(moved.x, kLargestGrowth * width / 2));
    area.top = std::min(area.top, std::max(moved.y, -kLargestGrowth * height / 2));
    area.bottom = std::max(area.bottom, std::min(moved.y, kLargestGrowth * height / 2));
  }
  straight = straight.then(translation(-area.left, -area.top));
  Page view = readPage(warp(image.darkness, straight.inverse(), static_cast<int>(area.width()),
                            static_cast<int>(area.height())),
                       photoPage.threshold);
  Homography toView = photoToPage.then(straight);
  UprightSheet best;
  double evidence = 0;
  for (int turn = 0; turn < 4; ++turn) {
    if (turn > 0) {
      toView = toView.then(
          {{0, -1, static_cast<double>(view.darkness.height), 1, 0, 0, 0, 0, 1}});
      view = turnPage(view);
    }
    Page page = view;
    std::vector<DigitGrid> grids = findDigitGrids(page);
    if (!grids.empty()) removeMarks(page, grids);
    AnswerBlocks found = findBlocks(page, evidence);
    if (found.blocks.empty()) continue;
    evidence = found.evidence;
    best = {std::move(page), toView.inverse(), std::move(found.blocks), std::move(grids)};
  }
  return best;
}

Box boxInPhoto(const Homography& toPhoto, const Rect& rect) {
  return {{toPhoto.apply({rect.left, rect.top}), toPhoto.apply({rect.right, rect.top}),
           toPhoto.apply({rect.right, rect.bottom}), toPhoto.apply({rect.left, rect.bottom})}};
}

Rect rectAround(Point center, double width, double height) {
  return {center.x - width / 2, center.y - height / 2, center.x + width / 2,
          center.y + height / 2};
}

std::vector<Question> makeQuestions(const UprightSheet& sheet, const Numbering& numbering) {
  std::vector<Question> questions;
  for (std::size_t b = 0; b < sheet.blocks.size(); ++b) {
    const Block& block = sheet.blocks[b];
    for (std::size_t r = 0; r < block.rows.size(); ++r) {
      Question question{numbering.numbers[b][r], {}};
      for (const Cell& cell : block.rows[r].cells) {
        question.options.push_back(boxInPhoto(
            sheet.toPhoto, rectAround(cell.center, block.boxWidth, block.boxHeight)));
      }
      questions.push_back(std::move(question));
    }
  }
  std::stable_sort(questions.begin(), questions.end(),
                   [](const Question& a, const Question& b) { return a.number < b.number; });
  return questions;
}

std::vector<WritingField> makeWritingFields(const UprightSheet& sheet) {
  std::vector<WritingField> fields;
  for (const WritingBlank& blank : findWritingBlanks(sheet.page, sheet.blocks, sheet.digitGrids)) {
    fields.push_back({{{sheet.toPhoto.apply({blank.left.x, blank.left.y - blank.height}),
                        sheet.toPhoto.apply({blank.right.x, blank.right.y - blank.height}),
                        sheet.toPhoto.apply(blank.right), sheet.toPhoto.apply(blank.left)}}});
  }
  return fields;
}

std::vector<NumberGrid> makeNumberGrids(const UprightSheet& sheet) {
  std::vector<NumberGrid> grids;
  for (const DigitGrid& grid : sheet.digitGrids) {
    NumberGrid result;
    for (const std::array<Rect, 10>& column : grid.columns) {
      std::array<Box, 10>& boxes = result.columns.emplace_back();
      for (std::size_t digit = 0; digit < boxes.size(); ++digit) {
        boxes[digit] = boxInPhoto(sheet.toPhoto, column[digit]);
      }
    }
    grids.push_back(std::move(result));
  }
  return grids;
}

// Tells whether one more row or block would lie outside the photo, so that nobody could know
// about it.
bool mayBeCutOff(const UprightSheet& sheet, const GrayImageView& photo) {
  const auto isOutside = [&](double x, double y) {
    const Point p = sheet.toPhoto.apply({x, y});
    return !(p.x > 0 && p.y > 0 && p.x < photo.width && p.y < photo.height);
  };
  double rowGap = 0;
  double blockGap = 0;
  double rightmost = 0;
  std::size_t mostRows = 0;
  for (const Block& block : sheet.blocks) {
    mostRows = std::max(mostRows, block.rows.size());
    rowGap = std::max(rowGap, block.rowStep);
    for (std::size_t i = 1; i < block.rows.size(); ++i) {
      rowGap = std::max(rowGap, block.rows[i].y - block.rows[i - 1].y);
    }
    rightmost = std::max(rightmost, block.rows.front().cells.back().center.x);
  }
  // The smallest distance from the last option of a block to the first of the next.
  for (const Block& block : sheet.blocks) {
    const double end = block.rows.front().cells.back().center.x;
    for (const Block& other : sheet.blocks) {
      const double gap = other.rows.front().cells.front().center.x - end;
      if (gap > block.optionStep && (blockGap == 0 || gap < blockGap)) blockGap = gap;
    }
  }
  return std::any_of(sheet.blocks.begin(), sheet.blocks.end(), [&](const Block& block) {
    const Row& last = block.rows.back();
    const double below = last.y + rowGap + block.boxHeight / 2;
    if (isOutside(last.cells.front().center.x, below) || isOutside(last.cells.back().center.x, below)) {
      return true;
    }
    const double end = block.rows.front().cells.back().center.x;
    // A last block with fewer rows is where the questions end.
    if (end < rightmost || block.rows.size() < mostRows) return false;
    // The numbers of a next block would be the first sign of it.
    const double beside = end + (blockGap > 0 ? blockGap - block.numberGap : block.optionStep);
    return isOutside(beside, block.rows.front().y) || isOutside(beside, last.y);
  });
}

// Tells whether print as tall as a question number stands right of the last block, at the
// same distance on many rows. That is another block, which was not found or is cut off.
bool hasRowsBeside(const UprightSheet& sheet) {
  return std::any_of(sheet.blocks.begin(), sheet.blocks.end(), [&](const Block& block) {
    const double from = block.rows.front().cells.back().center.x + block.boxWidth;
    const bool isLast = std::none_of(sheet.blocks.begin(), sheet.blocks.end(), [&](const Block& other) {
      return other.rows.front().cells.front().center.x > from;
    });
    if (!isLast) return false;
    std::vector<double> distances;
    for (const Row& row : block.rows) {
      const double start = row.cells.back().center.x;
      double nearest = kNextBlockReach * block.optionStep;
      for (const Component& component : sheet.page.components) {
        const Rect& box = component.box;
        if (box.left - start < block.boxWidth || box.left - start > nearest ||
            std::abs(box.centerY() - row.y) > block.textHeight / 2 ||
            std::abs(box.height() - block.textHeight) > block.textHeight * 0.3) {
          continue;
        }
        nearest = box.left - start;
      }
      if (nearest < kNextBlockReach * block.optionStep) distances.push_back(nearest);
    }
    const double usual = median(distances);
    const auto aligned = std::count_if(distances.begin(), distances.end(), [&](double distance) {
      return std::abs(distance - usual) < block.textHeight;
    });
    return aligned >= 2 && aligned * 2 >= std::ssize(block.rows);
  });
}

// Some questions can have fewer options than the others. Then the last ones are blank paper.
bool hasEmptyPlaces(const std::vector<Block>& blocks) {
  return std::any_of(blocks.begin(), blocks.end(), [](const Block& block) {
    return std::any_of(block.rows.begin(), block.rows.end(), [](const Row& row) {
      return std::any_of(row.cells.begin(), row.cells.end(), [](const Cell& cell) { return cell.ink < kBlankPaper; });
    });
  });
}

}

LayoutDetection detectLayout(const GrayImageView& photo) {
  if (photo.pixels == nullptr || std::min(photo.width, photo.height) < kSmallestSide) {
    return LayoutNotFound{NoLayoutReason::kPhotoTooSmall};
  }
  const Raster<std::uint8_t> gray = shrink(photo, kWorkingLongSide);
  const Homography toWorking{{static_cast<double>(gray.width) / photo.width, 0, 0, 0,
                              static_cast<double>(gray.height) / photo.height, 0, 0, 0, 1}};
  const InkImage image = separateInk(gray);
  UprightSheet sheet = findUprightSheet(image, toWorking);
  const LayoutNotFound notFound{image.isReadable() ? NoLayoutReason::kNoAnswerGrid
                                                   : NoLayoutReason::kPhotoUnclear};
  if (sheet.blocks.empty()) return notFound;

  std::vector<Doubt> doubts;
  const Numbering numbering = numberRows(sheet.page, sheet.blocks);
  if (numbering.numberedShare < kFewestNumbers) {
    return notFound;
  }
  if (mayBeCutOff(sheet, photo) || hasRowsBeside(sheet)) doubts.push_back(Doubt::kAnswersMayBeCutOff);
  const bool sameOptions = std::all_of(sheet.blocks.begin(), sheet.blocks.end(), [&](const Block& block) {
    return !block.openEnd &&
           block.rows.front().cells.size() == sheet.blocks.front().rows.front().cells.size();
  });
  if (!sameOptions) doubts.push_back(Doubt::kOptionLettersUnclear);
  if (!numbering.confirmed) doubts.push_back(Doubt::kQuestionNumbersUnclear);
  if (hasEmptyPlaces(sheet.blocks)) doubts.push_back(Doubt::kSomeMarksNotFound);
  if (numbering.goesOn || hasLeftoverOptions(sheet.page, sheet.blocks)) {
    doubts.push_back(Doubt::kSomeOptionsLeftOut);
  }
  if (std::any_of(sheet.digitGrids.begin(), sheet.digitGrids.end(),
                  [](const DigitGrid& grid) { return !grid.isEven; })) {
    doubts.push_back(Doubt::kNumberGridUnclear);
  }
  Layout layout{makeQuestions(sheet, numbering), makeWritingFields(sheet), makeNumberGrids(sheet)};
  if (layout.writingFields.empty() && layout.numberGrids.empty()) {
    doubts.push_back(Doubt::kNoIdentityFields);
  }
  if (doubts.empty()) return LayoutFound{std::move(layout)};
  return LayoutUnsure{std::move(layout), std::move(doubts)};
}

std::string_view describe(Doubt doubt) noexcept {
  switch (doubt) {
    case Doubt::kAnswersMayBeCutOff:
      return "Some answers may be outside the photo";
    case Doubt::kOptionLettersUnclear:
      return "The option letters could not be confirmed";
    case Doubt::kQuestionNumbersUnclear:
      return "The question numbers could not be confirmed";
    case Doubt::kSomeMarksNotFound:
      return "Some options were placed where nothing is printed";
    case Doubt::kSomeOptionsLeftOut:
      return "Some printed options may be missing from the layout";
    case Doubt::kNumberGridUnclear:
      return "The columns of the student number could not be confirmed";
    case Doubt::kNoIdentityFields:
      return "No identity fields were found";
  }
  return "Unknown doubt";
}

std::string_view describe(NoLayoutReason reason) noexcept {
  switch (reason) {
    case NoLayoutReason::kPhotoTooSmall:
      return "The photo is too small";
    case NoLayoutReason::kPhotoUnclear:
      return "The photo is too dark or too blurry";
    case NoLayoutReason::kNoAnswerGrid:
      return "No answer grid was found";
  }
  return "Unknown reason";
}

}
