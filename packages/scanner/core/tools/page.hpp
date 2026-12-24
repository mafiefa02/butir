#pragma once

#include "image.hpp"
#include "layout_file.hpp"
#include "random.hpp"

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace butir::tools {

enum class Style { kBubbles, kEmptyBubbles, kSquares, kLetters, kTable };

inline constexpr std::array kStyles{Style::kBubbles, Style::kEmptyBubbles, Style::kSquares,
                                    Style::kLetters, Style::kTable};

// Ways in which not all rows of a sheet are alike.
enum class Mix { kNone, kFewerOptions, kSpareRows, kSecondSection };

inline constexpr std::array kMixes{Mix::kFewerOptions, Mix::kSpareRows, Mix::kSecondSection};

enum class OtherPage { kQuestionPaper, kPlainText, kEssay, kTimetable, kGradeTable, kDesk };

inline constexpr std::array kOtherPages{OtherPage::kQuestionPaper, OtherPage::kPlainText,
                                        OtherPage::kEssay,         OtherPage::kTimetable,
                                        OtherPage::kGradeTable,    OtherPage::kDesk};

// A flat page before it is photographed. Positions are in its own pixels.
struct Page {
  ColorImage image;
  std::map<std::string, std::string> tags;
  std::optional<scanner::Layout> layout;
  SheetMarks marks;
};

// The shorter version is the same form with a few questions less.
enum class Version { kFull, kShorter };

// The form depends only on `print`, and the student only on `pen`. They may be one stream.
Page drawAnswerPage(Style style, Mix mix, bool filled, Version version, Random& print, Random& pen);
Page drawOtherPage(OtherPage kind, Random& random);

}
