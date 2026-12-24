#include "butir/reading.hpp"

#include "alignment.hpp"
#include "choices.hpp"
#include "form.hpp"
#include "image.hpp"
#include "page.hpp"
#include "pen.hpp"
#include "sections.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace butir::scanner {

namespace {

constexpr int kWorkingLongSide = 2000;
constexpr int kSmallestSide = 400;
// Smaller marks are dirt and noise more often than print. In widths of an option.
constexpr double kSmallestSavedMark = 0.3;
constexpr double kSteepestRow = 0.05;
// Fewer marks than this in the same places can be chance.
constexpr int kFewestMarks = 12;
// Where more answers than this are unclear, the clear ones cannot be trusted either.
constexpr double kFewestSure = 0.5;
constexpr std::ptrdiff_t kFewestToJudge = 10;

Box mapBox(Box box, const Homography& map) {
  for (Point& corner : box.corners) corner = map.apply(corner);
  return box;
}

template <typename Map>
Layout mapLayout(Layout layout, const Map& map) {
  for (Question& question : layout.questions) {
    for (Box& option : question.options) option = map(option);
  }
  for (WritingField& field : layout.writingFields) field.area = map(field.area);
  for (NumberGrid& grid : layout.numberGrids) {
    for (auto& column : grid.columns) {
      for (Box& digit : column) digit = map(digit);
    }
  }
  return layout;
}

Homography quarterTurns(int turns, double width, double height) {
  Homography result;
  for (int i = 0; i < turns; ++i) {
    result = result.then({{0, -1, height, 1, 0, 0, 0, 0, 1}});
    std::swap(width, height);
  }
  return result;
}

std::vector<PrintedMark> turnMarks(std::vector<PrintedMark> marks, const Homography& turn, int turns) {
  for (PrintedMark& mark : marks) {
    mark.center = turn.apply(mark.center);
    if (turns % 2 == 1) std::swap(mark.width, mark.height);
  }
  return marks;
}

struct FlatPhoto {
  InkImage ink;
  std::vector<PrintedMark> marks;
  double width;
  double height;
  Homography fromPhoto;
  Homography toWorking;
};

// The boxes are in the ink image, and `flat` has the same ones on the flattened sheet.
std::vector<Place> makePlaces(const std::vector<Box>& boxes, const std::vector<Box>& flat, double width) {
  std::vector<Place> places;
  for (std::size_t i = 0; i < boxes.size(); ++i) {
    const Point center = centerOf(flat[i]);
    places.push_back({boxes[i], {center.x / width, center.y / width}});
  }
  return places;
}

// The rows are the questions, in their order in the layout.
PenTable viewQuestions(const InkImage& ink, const Layout& layout, const Layout& flat) {
  std::vector<std::vector<std::vector<Place>>> places;
  const std::vector<Section> sections = findSections(flat.questions);
  for (const Section& section : sections) {
    auto& rows = places.emplace_back();
    const double width = widthOf(flat.questions[section.questions.front()].options.front());
    for (const std::size_t i : section.questions) {
      rows.push_back(makePlaces(layout.questions[i].options, flat.questions[i].options, width));
    }
  }
  PenTable table = viewPens(ink, places);
  std::vector<std::vector<PenView>> inOrder(layout.questions.size());
  std::size_t row = 0;
  for (const Section& section : sections) {
    for (const std::size_t i : section.questions) inOrder[i] = std::move(table.rows[row++]);
  }
  table.rows = std::move(inOrder);
  return table;
}

// The rows are the columns of the grid, so that its digits are places in a row.
PenTable viewDigits(const InkImage& ink, const NumberGrid& grid, const NumberGrid& flat) {
  std::vector<std::vector<Place>> rows;
  const double width = widthOf(flat.columns.front().front());
  for (std::size_t i = 0; i < grid.columns.size(); ++i) {
    rows.push_back(makePlaces({grid.columns[i].begin(), grid.columns[i].end()},
                              {flat.columns[i].begin(), flat.columns[i].end()}, width));
  }
  return viewPens(ink, {rows});
}

bool isSure(const Choice& choice) {
  return std::holds_alternative<Chosen>(choice) || std::holds_alternative<Blank>(choice);
}

// False for a layout that has nothing to read, or that was not saved whole.
bool isComplete(const Layout& layout) {
  return !layout.questions.empty() &&
         std::none_of(layout.questions.begin(), layout.questions.end(),
                      [](const Question& question) { return question.options.empty(); }) &&
         std::none_of(layout.numberGrids.begin(), layout.numberGrids.end(),
                      [](const NumberGrid& grid) { return grid.columns.empty(); });
}

bool isTooSmall(const GrayImageView& photo) {
  return photo.pixels == nullptr || std::min(photo.width, photo.height) < kSmallestSide;
}

// The rows and columns of options, as they lie on the image.
std::vector<Chain> findChains(const Layout& layout, const Homography& toImage) {
  std::vector<Chain> chains;
  Point along{0, 0};
  const auto add = [&](std::vector<Point>& points) {
    if (points.size() >= 2) {
      // Questions that are numbered across follow each other along a row.
      const Point way{points.back().x - points.front().x, points.back().y - points.front().y};
      const double parallel = std::abs(way.x * along.x + way.y * along.y);
      const double crossing = std::abs(way.x * along.y - way.y * along.x);
      chains.push_back({points, parallel > crossing});
    }
    points.clear();
  };
  std::size_t mostOptions = 0;
  for (const Question& question : layout.questions) {
    mostOptions = std::max(mostOptions, question.options.size());
    std::vector<Point> row;
    for (const Box& option : question.options) row.push_back(toImage.apply(centerOf(option)));
    along = {along.x + row.back().x - row.front().x, along.y + row.back().y - row.front().y};
    add(row);
  }
  for (std::size_t option = 0; option < mostOptions; ++option) {
    std::vector<Point> column;
    for (const Question& question : layout.questions) {
      if (question.options.size() <= option) continue;
      const Point next = toImage.apply(centerOf(question.options[option]));
      if (column.size() >= 2) {
        // The next block of questions starts where the step changes.
        const Point a = column[column.size() - 2];
        const Point b = column.back();
        const double off = std::hypot(next.x - 2 * b.x + a.x, next.y - 2 * b.y + a.y);
        if (off > 0.5 * std::hypot(b.x - a.x, b.y - a.y)) add(column);
      }
      column.push_back(next);
    }
    add(column);
  }
  // On a photo that is turned a quarter, the rows of the sheet are upright.
  if (std::abs(along.y) > std::abs(along.x)) {
    for (Chain& chain : chains) chain.level = !chain.level;
  }
  return chains;
}

// How far the steepest row or column of the flattened page leans, as a slope.
double steepest(const std::vector<Chain>& chains, const Homography& toPage) {
  double most = 0;
  for (const Chain& chain : chains) {
    const Point from = toPage.apply(chain.points.front());
    const Point to = toPage.apply(chain.points.back());
    const double x = std::abs(to.x - from.x);
    const double y = std::abs(to.y - from.y);
    most = std::max(most, chain.level ? y / x : x / y);
  }
  return most;
}

// The marks that repeat tell how to flatten the photo. If that goes wrong on a small form, a
// known layout helps.
FlatPhoto flattenPhoto(const GrayImageView& photo, const Layout* layout) {
  const Raster<std::uint8_t> gray = shrink(photo, kWorkingLongSide);
  const Homography toWorking{{static_cast<double>(gray.width) / photo.width, 0, 0, 0,
                              static_cast<double>(gray.height) / photo.height, 0, 0, 0, 1}};
  FlatPhoto result{separateInk(gray), {}, 0, 0, {}, toWorking};
  const std::vector<Chain> known = layout == nullptr ? std::vector<Chain>{} : findChains(*layout, toWorking);
  FlatPage flat = flattenPage(result.ink);
  if (steepest(known, flat.fromImage) > kSteepestRow) flat = flattenPage(result.ink, known);
  for (const Mark& mark : flat.page.marks) {
    result.marks.push_back({{mark.box.centerX(), mark.box.centerY()}, mark.box.width(), mark.box.height()});
  }
  result.width = flat.page.darkness.width;
  result.height = flat.page.darkness.height;
  result.fromPhoto = toWorking.then(flat.fromImage);
  return result;
}

}

std::variant<SavedLayout, SheetRejected> saveLayout(const GrayImageView& photo, const Layout& confirmed) {
  if (isTooSmall(photo)) return SheetRejected{RejectReason::kPhotoTooSmall};
  if (!isComplete(confirmed)) return SheetRejected{RejectReason::kOtherLayout};
  const FlatPhoto flat = flattenPhoto(photo, &confirmed);
  // The corners of the boxes tell which side is up.
  Point up{0, 0};
  for (const Question& question : confirmed.questions) {
    for (const Box& option : question.options) {
      const Box box = mapBox(option, flat.fromPhoto);
      up = {up.x + box.corners[0].x - box.corners[3].x, up.y + box.corners[0].y - box.corners[3].y};
    }
  }
  const int turns = std::abs(up.y) > std::abs(up.x) ? (up.y < 0 ? 0 : 2) : (up.x < 0 ? 1 : 3);
  const Homography turn = quarterTurns(turns, flat.width, flat.height);
  const Homography toSaved = flat.fromPhoto.then(turn);
  SavedLayout saved{mapLayout(confirmed, [&](const Box& box) { return mapBox(box, toSaved); }), {}, {}, {}};
  const double smallest = kSmallestSavedMark * widthOf(saved.layout.questions.front().options.front());
  saved.marks = turnMarks(flat.marks, turn, turns);
  std::erase_if(saved.marks, [&](const PrintedMark& mark) {
    // Nothing of a handwritten name may stay, not even where its letters are.
    const std::vector<WritingField>& fields = saved.layout.writingFields;
    return std::max(mark.width, mark.height) < smallest ||
           std::any_of(fields.begin(), fields.end(), [&](const WritingField& field) { return isInside(field.area, mark.center); });
  });
  // Later photos could not be lined up with a sheet that shows less print than it has options.
  std::size_t options = 0;
  for (const Question& question : confirmed.questions) options += question.options.size();
  if (saved.marks.size() < options) return SheetRejected{RejectReason::kPhotoUnclear};

  const Homography toInk = toSaved.inverse().then(flat.toWorking);
  const auto inInk = [&](const Box& box) { return mapBox(box, toInk); };
  const PenTable table = viewQuestions(flat.ink, mapLayout(saved.layout, inInk), saved.layout);
  for (const PrintLook& look : table.looks) saved.optionShapes.push_back(shrinkPrint(look));
  for (std::vector<Box>& places : placesBeside(saved.layout.questions)) {
    std::vector<Box> here = places;
    std::transform(here.begin(), here.end(), here.begin(), inInk);
    if (areEmpty(flat.ink, here, table.looks)) saved.emptyPlaces.push_back(std::move(places));
  }
  return saved;
}

SheetReading readSheet(const GrayImageView& photo, const SavedLayout& saved) {
  if (isTooSmall(photo)) return SheetRejected{RejectReason::kPhotoTooSmall};
  if (!isComplete(saved.layout)) return SheetRejected{RejectReason::kOtherLayout};
  const FlatPhoto flat = flattenPhoto(photo, nullptr);
  const Alignment alignment = alignSheet(saved, flat.marks, flat.width, flat.height);
  if (alignment.found < kFewestMarks) {
    return SheetRejected{flat.ink.isReadable() ? RejectReason::kOtherLayout : RejectReason::kPhotoUnclear};
  }
  const Homography toPhoto =
      flat.fromPhoto.then(quarterTurns(alignment.turns, flat.width, flat.height)).inverse();
  SheetRead read{{}, {}, mapLayout(saved.layout, [&](const Box& box) { return mapBox(alignment.map.apply(box), toPhoto); })};
  if (isCutOff(read.layout, photo)) return SheetRejected{RejectReason::kSheetCutOff};
  const Layout inInk = mapLayout(read.layout, [&](const Box& box) { return mapBox(box, flat.toWorking); });
  const PenTable table = viewQuestions(flat.ink, inInk, saved.layout);
  if (!showsOptions(table) || !isSurelyAligned(alignment, table, saved.optionShapes)) {
    return SheetRejected{flat.ink.isReadable() ? RejectReason::kOtherLayout : RejectReason::kPhotoUnclear};
  }
  const Homography toInk = toPhoto.then(flat.toWorking);
  const bool hasMoreOptions = std::any_of(saved.emptyPlaces.begin(), saved.emptyPlaces.end(), [&](std::vector<Box> places) {
    for (Box& box : places) box = mapBox(alignment.map.apply(box), toInk);
    return holdsOptions(flat.ink, places, table.looks);
  });
  const Homography turn = quarterTurns(alignment.turns, flat.width, flat.height);
  const std::vector<PrintedMark> upright = turnMarks(flat.marks, turn, alignment.turns);
  if (hasMoreOptions ||
      hasBlockBeside(flat.ink, upright, turn.inverse().then(flat.fromPhoto.inverse()).then(flat.toWorking), saved,
                    alignment.map, table.looks)) {
    return SheetRejected{RejectReason::kOtherLayout};
  }

  ReadChoices answers = readChoices(table);
  read.answers = std::move(answers.choices);
  const auto sure = std::count_if(read.answers.begin(), read.answers.end(), isSure);
  if (std::ssize(read.answers) >= kFewestToJudge && sure < kFewestSure * static_cast<double>(read.answers.size())) {
    return SheetRejected{RejectReason::kMarksUnclear};
  }
  for (std::size_t g = 0; g < inInk.numberGrids.size(); ++g) {
    const PenTable grid = viewDigits(flat.ink, inInk.numberGrids[g], saved.layout.numberGrids[g]);
    std::vector<Choice> digits = readChoices(grid).choices;
    if (!showsDigits(grid)) digits.assign(digits.size(), Unclear{});
    // Where the photo loses marks among the answers, it can lose digits too.
    if (answers.mayMissMarks) {
      std::replace_if(
          digits.begin(), digits.end(),
          [](const Choice& digit) { return std::holds_alternative<Blank>(digit); }, Choice{Unclear{}});
    }
    read.studentNumbers.push_back(std::move(digits));
  }
  return read;
}

std::string_view describe(RejectReason reason) noexcept {
  switch (reason) {
    case RejectReason::kPhotoTooSmall: return "The photo is too small";
    case RejectReason::kPhotoUnclear: return "The photo is too dark or too blurry";
    case RejectReason::kSheetCutOff: return "A part of the sheet is outside the photo";
    case RejectReason::kOtherLayout: return "The sheet does not match the saved layout";
    case RejectReason::kMarksUnclear: return "The marks are too faint or too crowded to read";
  }
  return "Unknown reason";
}

}
