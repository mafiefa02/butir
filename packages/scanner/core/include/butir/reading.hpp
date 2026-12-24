#pragma once

#include "butir/layout.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>
#include <vector>

namespace butir::scanner {

// The place and size of something printed on the sheet, such as a letter or a bubble. It
// does not say what is printed there.
struct PrintedMark {
  Point center;
  double width;
  double height;
};

// The usual look of one printed option, as 16 rows of 16 darkness values. It is an average of
// many places, so it shows the print and nothing that a student wrote.
struct PrintShape {
  std::array<std::uint8_t, 256> darkness;
};

// What the phone keeps after the teacher confirms the first sheet. All positions are on the
// flattened sheet, upright and in one unit of length, so they do not fit the first photo.
struct SavedLayout {
  Layout layout;
  // Later photos are lined up with these. Pen marks on the first sheet may be among them, but
  // nothing from the writing fields.
  std::vector<PrintedMark> marks;
  // Where the next question or option would be if the form had more of them. Each list is one
  // row or column of places. If a photo has options there, it shows another form.
  std::vector<std::vector<Box>> emptyPlaces;
  // One for each option, A first. They tell which side of a later photo is up.
  std::vector<PrintShape> optionShapes;
};

enum class RejectReason {
  kPhotoTooSmall,
  kPhotoUnclear,
  kSheetCutOff,
  kOtherLayout,
  // So many answers are unclear that the others cannot be trusted either.
  kMarksUnclear,
};

struct SheetRejected {
  RejectReason reason;
};

// `confirmed` has the positions in this photo, as detectLayout returns them.
std::variant<SavedLayout, SheetRejected> saveLayout(const GrayImageView& photo,
                                                    const Layout& confirmed);

// Options and digits are counted from 0. Only Chosen is an answer that needs no check.
struct Chosen {
  std::size_t option;
};

struct Blank {};

struct SeveralMarked {
  std::vector<std::size_t> options;
};

// A faint mark, a mark that was taken back, or anything else that has no sure meaning. The
// options that may be marked can be none.
struct Unclear {
  std::vector<std::size_t> options;
};

using Choice = std::variant<Chosen, Blank, SeveralMarked, Unclear>;

struct SheetRead {
  // One for each question, in the order of the layout.
  std::vector<Choice> answers;
  // One for each column of each number grid.
  std::vector<std::vector<Choice>> studentNumbers;
  // The saved layout with its positions in this photo.
  Layout layout;
};

using SheetReading = std::variant<SheetRead, SheetRejected>;

SheetReading readSheet(const GrayImageView& photo, const SavedLayout& saved);

std::string_view describe(RejectReason reason) noexcept;

}
