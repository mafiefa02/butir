#include "image_file.hpp"
#include "layout_file.hpp"
#include "score.hpp"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace butir::scanner;
using namespace butir::tools;

namespace {

int failures = 0;

void check(bool passed, const std::string& what) {
  if (passed) return;
  ++failures;
  std::cerr << "Failed: " << what << '\n';
}

Box boxAt(double x, double y, double side = 40) {
  return {{Point{x, y}, Point{x + side, y}, Point{x + side, y + side}, Point{x, y + side}}};
}

// Two columns of five questions with four options, a name field and a number grid.
LayoutFile makeTruth() {
  Layout layout;
  for (int i = 0; i < 10; ++i) {
    Question question{.number = i + 1, .options = {}};
    for (int option = 0; option < 4; ++option) {
      question.options.push_back(boxAt(100 + 500 * (i / 5) + 60 * option, 600.25 + 60 * (i % 5)));
    }
    layout.questions.push_back(question);
  }
  layout.writingFields.push_back({boxAt(100, 50, 300)});
  NumberGrid grid;
  for (int column = 0; column < 3; ++column) {
    std::array<Box, 10> digits{};
    for (int digit = 0; digit < 10; ++digit) digits[static_cast<std::size_t>(digit)] = boxAt(800 + 50 * column, 50 + 50 * digit);
    grid.columns.push_back(digits);
  }
  layout.numberGrids.push_back(grid);
  SheetMarks marks{.questions = std::vector<QuestionMarks>(10), .numberGrids = {std::vector<std::vector<int>>(3)}};
  marks.questions[2] = {.marked = {1, 3}, .struckOut = {0}};
  marks.numberGrids[0][1] = {7};
  return {.imageWidth = 1200, .imageHeight = 1600, .tags = {{"style", "bubbles"}}, .layout = layout, .marks = marks};
}

std::string errorOf(const std::string& text) {
  std::istringstream input{text};
  try {
    readLayoutFile(input);
  } catch (const std::runtime_error& error) {
    return error.what();
  }
  return "";
}

void testLayoutFile() {
  for (LayoutFile file : {makeTruth(), LayoutFile{.imageWidth = 9, .imageHeight = 8, .tags = {{"kind", "a desk"}}, .layout = {}, .marks = {}}}) {
    std::ostringstream first;
    writeLayoutFile(first, file);
    std::istringstream input{first.str()};
    const LayoutFile copy = readLayoutFile(input);
    std::ostringstream second;
    writeLayoutFile(second, copy);
    check(first.str() == second.str(), "a layout file must survive writing and reading");
    check(copy.tags == file.tags, "tags must survive writing and reading");
    check(copy.marks == file.marks, "marks must survive writing and reading");
    check(copy.layout.has_value() == file.layout.has_value(), "no-layout must survive writing and reading");
    if (file.layout) {
      check(scoreSheet(file, LayoutFound{*copy.layout}).outcome == Outcome::kRight, "the positions must survive");
    }
  }

  const std::string start = "butir-layout 1\nimage 100 100\n# a remark\n\nquestion 1\n";
  const std::string option = "option 1 1 2 1 2 2 1 2\n";
  check(errorOf(start + option).empty(), "a good file must be accepted");
  check(errorOf(start + "option 1 1 2 1 2 2 1\n").starts_with("line 6:"), "a short option must name its line");
  check(errorOf(start + option + "option 1 1 2 1 2 2 1 2 3\n").starts_with("line 7:"), "a long option must name its line");
  check(errorOf(start + option + "bubble 1\n").starts_with("line 7:"), "an unknown word must name its line");
  check(!errorOf("butir-layout 1\nimage 100 100\nmarked 1\n").empty(), "a mark needs a question");
  check(!errorOf(start + option + "marked-digit 0 1\n").empty(), "a marked digit needs a number grid");
  check(!errorOf(start).empty(), "a question without options must be rejected");
  check(!errorOf(start + option + "no-layout\n").empty(), "no-layout with a question must be rejected");
  check(!errorOf(start + option + "number-grid 1\ndigit 1 1 2 1 2 2 1 2\n").empty(), "a short number grid must be rejected");
}

// The photo a phone saves when `orientation` is needed to show it upright.
std::vector<std::uint8_t> makeJpeg(int orientation) {
  ColorImage stored{64, 32, Color{250, 250, 250}};
  // The top left corner of the stored picture is dark.
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 16; ++x) stored.at(x, y)[0] = stored.at(x, y)[1] = stored.at(x, y)[2] = 0;
  }
  std::vector<std::uint8_t> bytes = encodeJpeg(stored, 95);
  const std::vector<std::uint8_t> exif{
      0xFF, 0xE1, 0, 34, 'E', 'x', 'i', 'f', 0, 0, 'M', 'M', 0, 42, 0, 0, 0, 8,
      0, 1, 0x01, 0x12, 0, 3, 0, 0, 0, 1, 0, static_cast<std::uint8_t>(orientation), 0, 0, 0, 0, 0, 0};
  bytes.insert(bytes.begin() + 2, exif.begin(), exif.end());
  return bytes;
}

void testOrientation() {
  struct Case {
    int orientation;
    bool darkOnRight;
    bool darkAtBottom;
  };
  // Where the stored top left corner ends up, from the EXIF standard.
  for (const auto [orientation, darkOnRight, darkAtBottom] :
       {Case{1, false, false}, Case{2, true, false}, Case{3, true, true}, Case{4, false, true},
        Case{5, false, false}, Case{6, true, false}, Case{7, true, true}, Case{8, false, true}}) {
    const ColorImage image = decodeImage(makeJpeg(orientation));
    const std::string name = "orientation " + std::to_string(orientation);
    check(image.width == (orientation >= 5 ? 32 : 64) && image.height == (orientation >= 5 ? 64 : 32), name + " size");
    for (const bool right : {false, true}) {
      for (const bool bottom : {false, true}) {
        const bool isDark = image.at(right ? image.width - 4 : 3, bottom ? image.height - 4 : 3)[1] < 128;
        check(isDark == (right == darkOnRight && bottom == darkAtBottom), name + " corner");
      }
    }
  }
}

void testUnreadablePhotos() {
  const auto isRejected = [](const std::vector<std::uint8_t>& bytes) {
    try {
      decodeImage(bytes);
      return false;
    } catch (const std::runtime_error&) {
      return true;
    }
  };
  const std::vector<std::uint8_t> jpeg = makeJpeg(1);
  check(isRejected({}), "an empty file must be rejected");
  check(isRejected({jpeg.begin(), jpeg.begin() + 60}), "a JPEG that ends in its header must be rejected");
  check(isRejected({0, 0, 0, 24, 'f', 't', 'y', 'p', 'h', 'e', 'i', 'c'}), "a HEIC must be rejected");
}

void testScore() {
  const LayoutFile truth = makeTruth();
  const Layout right = *truth.layout;
  const auto outcomeOf = [&](const Layout& layout) { return scoreSheet(truth, LayoutFound{layout}).outcome; };
  const auto unsureOutcomeOf = [&](const Layout& layout) { return scoreSheet(truth, LayoutUnsure{layout, {}}).outcome; };
  const auto shifted = [&](double pixels) {
    Layout layout = right;
    for (Point& corner : layout.questions[4].options[1].corners) corner.x += pixels;
    return layout;
  };
  Layout reordered = right;
  std::swap(reordered.questions[0], reordered.questions[7]);
  check(outcomeOf(right) == Outcome::kRight, "the true layout is right");
  check(outcomeOf(reordered) == Outcome::kRight, "the order of the questions does not matter");
  check(outcomeOf(shifted(9)) == Outcome::kRight, "an option less than a quarter box off is right");
  check(unsureOutcomeOf(right) == Outcome::kRightButUnsure, "a right guess is right but unsure");

  Layout missing = right;
  missing.questions.pop_back();
  Layout renumbered = right;
  renumbered.questions[9].number = 11;
  Layout extraOption = right;
  extraOption.questions[3].options.push_back(boxAt(340, 780));
  Layout upsideDown = right;
  for (Question& question : upsideDown.questions) {
    for (Box& box : question.options) box = {{box.corners[2], box.corners[3], box.corners[0], box.corners[1]}};
  }
  for (const Layout& wrong : {shifted(11), missing, renumbered, extraOption, upsideDown, Layout{}}) {
    const SheetScore score = scoreSheet(truth, LayoutFound{wrong});
    check(score.outcome == Outcome::kWrongWithoutFlag, "a wrong LayoutFound is wrong without a flag");
    check(!score.reason.empty(), "a wrong sheet has a reason");
    check(unsureOutcomeOf(wrong) == Outcome::kWrongButFlagged, "a wrong guess is flagged");
  }
  const LayoutNotFound notFound{NoLayoutReason::kNoAnswerGrid};
  check(scoreSheet(truth, notFound).outcome == Outcome::kNotFound, "a missed sheet is not found");

  LayoutFile otherPage = truth;
  otherPage.layout.reset();
  LayoutFile cutOff = truth;
  cutOff.imageWidth = 750;
  check(scoreSheet(otherPage, notFound).outcome == Outcome::kRight, "no layout on another page is right");
  check(scoreSheet(otherPage, LayoutUnsure{right, {}}).outcome == Outcome::kWrongButFlagged, "a guess on another page is flagged");
  check(scoreSheet(otherPage, LayoutFound{right}).outcome == Outcome::kWrongWithoutFlag, "a layout on another page is wrong");
  check(scoreSheet(cutOff, notFound).outcome == Outcome::kRight, "no layout on a cut-off sheet is right");
  check(scoreSheet(cutOff, LayoutUnsure{right, {}}).outcome == Outcome::kRight, "a flag on a cut-off sheet is right");
  check(scoreSheet(cutOff, LayoutFound{right}).outcome == Outcome::kWrongWithoutFlag, "certainty on a cut-off sheet is wrong");

  Layout identity = right;
  identity.writingFields.push_back({boxAt(500, 50, 200)});
  identity.numberGrids[0].columns.pop_back();
  const SheetScore score = scoreSheet(truth, LayoutFound{identity});
  check(score.outcome == Outcome::kRight, "identity mistakes do not change the outcome");
  check(score.identity.fieldsFound == 1 && score.identity.fieldsMissed == 0 && score.identity.fieldsExtra == 1, "fields are counted");
  check(score.identity.gridsFound == 0 && score.identity.gridsMissed == 1 && score.identity.gridsExtra == 1, "a grid needs the right columns");
}

}

int main() {
  testLayoutFile();
  testOrientation();
  testUnreadablePhotos();
  testScore();
  return failures == 0 ? 0 : 1;
}
