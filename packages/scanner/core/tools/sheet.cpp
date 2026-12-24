#include "sheet.hpp"

#include "page.hpp"

#include <vector>

namespace butir::tools {

namespace {

std::string_view nameOf(Style style) {
  switch (style) {
    case Style::kBubbles: return "bubbles";
    case Style::kEmptyBubbles: return "empty-bubbles";
    case Style::kSquares: return "squares";
    case Style::kLetters: return "letters";
    case Style::kTable: return "table";
  }
  return "";
}

std::string_view nameOf(Mix mix) {
  switch (mix) {
    case Mix::kNone: return "none";
    case Mix::kFewerOptions: return "fewer-options";
    case Mix::kSpareRows: return "spare-rows";
    case Mix::kSecondSection: return "second-section";
  }
  return "";
}

scanner::Box moveToPhoto(scanner::Box box, const Warp& warp) {
  for (auto& corner : box.corners) corner = warp.toPhoto(corner);
  return box;
}

scanner::Layout moveToPhoto(scanner::Layout layout, const Warp& warp) {
  for (auto& question : layout.questions) {
    for (auto& option : question.options) option = moveToPhoto(option, warp);
  }
  for (auto& field : layout.writingFields) field.area = moveToPhoto(field.area, warp);
  for (auto& grid : layout.numberGrids) {
    for (auto& column : grid.columns) {
      for (auto& digit : column) digit = moveToPhoto(digit, warp);
    }
  }
  return layout;
}

// The turns of 13, 11, 9, 5 and 2 share no factor, so they never line up.
Page drawForm(int index, bool filled, Version version, Random& print, Random& pen) {
  constexpr int kOneMixedPageIn = 13;
  const Mix mix = index % kOneMixedPageIn == kOneMixedPageIn - 1
                      ? kMixes[static_cast<std::size_t>(index / kOneMixedPageIn) % kMixes.size()]
                      : Mix::kNone;
  const Style style = kStyles[static_cast<std::size_t>(index) % kStyles.size()];
  Page page = drawAnswerPage(style, mix, filled, version, print, pen);
  if (mix != Mix::kNone) page.tags["mix"] = nameOf(mix);
  page.tags["style"] = nameOf(style);
  return page;
}

Page drawOther(int turn, Random& random) {
  Page page = drawOtherPage(kOtherPages[static_cast<std::size_t>(turn) % kOtherPages.size()], random);
  page.tags["style"] = "none";
  return page;
}

Page drawPage(int index, Random& random) {
  constexpr int kOneOtherPageIn = 11;
  if (index % kOneOtherPageIn == kOneOtherPageIn - 1) return drawOther(index / kOneOtherPageIn, random);
  return drawForm(index, index % 2 == 0, Version::kFull, random, random);
}

Sheet photograph(Page page, Condition condition, Random& random) {
  std::vector<scanner::Point> answers;
  if (page.layout) {
    for (const auto& question : page.layout->questions) {
      for (const auto& option : question.options) {
        answers.push_back({(option.corners[0].x + option.corners[2].x) / 2,
                           (option.corners[0].y + option.corners[2].y) / 2});
      }
    }
  }
  Photo photo = takePhoto(page.image, condition, answers, random);

  LayoutFile truth{
      .imageWidth = photo.image.width,
      .imageHeight = photo.image.height,
      .tags = std::move(page.tags),
      .layout = std::nullopt,
      .marks = std::move(page.marks),
  };
  truth.tags["condition"] = nameOf(condition);
  if (page.layout) truth.layout = moveToPhoto(*std::move(page.layout), photo.warp);
  return {std::move(photo.image), photo.jpegQuality, std::move(truth)};
}

}

std::string_view nameOf(Condition condition) {
  switch (condition) {
    case Condition::kFlat: return "flat";
    case Condition::kTilt: return "tilt";
    case Condition::kShadow: return "shadow";
    case Condition::kDim: return "dim";
    case Condition::kBlur: return "blur";
    case Condition::kPhotocopy: return "photocopy";
    case Condition::kPhone: return "phone";
    case Condition::kTurned: return "turned";
    case Condition::kCutOff: return "cut-off";
  }
  return "";
}

std::optional<Condition> conditionNamed(std::string_view name) {
  for (const Condition condition : kConditions) {
    if (nameOf(condition) == name) return condition;
  }
  return std::nullopt;
}

Sheet makeSheet(std::uint64_t seed, int index) {
  Random random{seed * 1'000'003 + static_cast<std::uint64_t>(index)};
  Page page = drawPage(index, random);
  return photograph(std::move(page), kConditions[static_cast<std::size_t>(index) % kConditions.size()], random);
}

std::string_view nameOf(SetPhoto photo) {
  switch (photo) {
    case SetPhoto::kFirst: return "first";
    case SetPhoto::kFlat: return nameOf(Condition::kFlat);
    case SetPhoto::kTilt: return nameOf(Condition::kTilt);
    case SetPhoto::kShadow: return nameOf(Condition::kShadow);
    case SetPhoto::kDim: return nameOf(Condition::kDim);
    case SetPhoto::kBlur: return nameOf(Condition::kBlur);
    case SetPhoto::kPhotocopy: return nameOf(Condition::kPhotocopy);
    case SetPhoto::kPhone: return nameOf(Condition::kPhone);
    case SetPhoto::kTurned: return nameOf(Condition::kTurned);
    case SetPhoto::kCutOff: return nameOf(Condition::kCutOff);
    case SetPhoto::kShorterVersion: return "shorter-version";
    case SetPhoto::kOtherPage: return "other-page";
  }
  return "";
}

Sheet makeSetPhoto(std::uint64_t seed, int index, SetPhoto photo) {
  const std::uint64_t form = seed * 1'000'003 + static_cast<std::uint64_t>(index);
  Random print{form};
  Random student{(form << 8) + static_cast<std::uint64_t>(photo) + 1};
  if (photo == SetPhoto::kOtherPage) return photograph(drawOther(index, student), Condition::kPhone, student);

  // The cut-off condition comes last and is left out here.
  const auto turn = static_cast<std::size_t>(index) + (photo == SetPhoto::kFirst ? 0 : 3);
  const Condition condition = conditionNamed(nameOf(photo)).value_or(kConditions[turn % (kConditions.size() - 1)]);
  const bool filled = photo != SetPhoto::kFirst || index % 2 == 0;
  const Version version = photo == SetPhoto::kShorterVersion ? Version::kShorter : Version::kFull;
  Page page = drawForm(index, filled, version, print, student);
  return photograph(std::move(page), condition, student);
}

}
