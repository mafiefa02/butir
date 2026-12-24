#include "butir/reading.hpp"
#include "canvas.hpp"
#include "parallel.hpp"
#include "sheet.hpp"

#include <cmath>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

using namespace butir::scanner;
using namespace butir::tools;

namespace {

int failures = 0;
std::mutex failuresLock;

void check(bool passed, const std::string& what) {
  if (passed) return;
  const std::lock_guard lock{failuresLock};
  ++failures;
  std::cerr << "Failed: " << what << '\n';
}

// A plain form that is drawn here, so that each test decides what the student did.
class Form {
 public:
  explicit Form(int questions) : questions_{questions}, page_{900, 1270, Color{250, 250, 248}}, canvas_{page_} {
    const Font& font = fonts().sansBold;
    canvas_.text(font, 34, {250, 90}, "LEMBAR JAWABAN", kPrint);
    canvas_.text(font, 22, {90, 150}, "Nama :", kPrint);
    canvas_.text(font, 22, {90, 200}, "Kelas dan mata pelajaran", kPrint);
    for (int i = 0; i < questions; ++i) {
      canvas_.text(font, 22, {130, 308.0 + kRow * i}, std::to_string(i + 1), kPrint);
      Question question{.number = i + 1, .options = {}};
      for (int option = 0; option < 4; ++option) {
        const Point at = centre(i, option);
        const char letter = static_cast<char>('A' + option);
        canvas_.strokeCircle(at, 17, 2.4, kPrint);
        canvas_.text(font, 20, {at.x - font.inkCentre(letter, 20), at.y + font.capHeight(20) / 2}, {&letter, 1}, kPrint);
        question.options.push_back({{Point{at.x - 18, at.y - 18}, Point{at.x + 18, at.y - 18},
                                     Point{at.x + 18, at.y + 18}, Point{at.x - 18, at.y + 18}}});
      }
      layout_.questions.push_back(std::move(question));
    }
  }

  void shade(int question, int option, double darkness = 0.95) {
    canvas_.line(centre(question, option), {centre(question, option).x + 0.1, centre(question, option).y}, 28, pen(darkness));
  }
  void cross(int question, int option) {
    const Point at = centre(question, option);
    canvas_.line({at.x - 20, at.y - 20}, {at.x + 20, at.y + 20}, 4, pen(0.95));
    canvas_.line({at.x + 20, at.y - 20}, {at.x - 20, at.y + 20}, 4, pen(0.95));
  }
  void strikeOut(int question, int option) {
    const Point at = centre(question, option);
    for (const double y : {-6.0, 6.0}) canvas_.line({at.x - 36, at.y + y}, {at.x + 36, at.y + y}, 4, pen(0.95));
  }
  // Every question except the first ones gets one clear answer.
  void fillFrom(int first) {
    for (int i = first; i < questions_; ++i) cross(i, i % 4);
  }

  const Layout& layout() const { return layout_; }
  GrayImage photo() const { return toGray(page_); }

 private:
  static constexpr double kRow = 44;
  static constexpr Ink kPrint{.color = {30, 30, 30}};
  static Ink pen(double darkness) { return {.color = {30, 45, 150}, .opacity = darkness}; }
  static Point centre(int question, int option) { return {220.0 + 62 * option, 300.0 + kRow * question}; }

  int questions_;
  ColorImage page_;
  Canvas canvas_;
  Layout layout_;
};

SavedLayout save(const Form& form) {
  const GrayImage photo = form.photo();
  auto saved = saveLayout(photo.view(), form.layout());
  if (!std::holds_alternative<SavedLayout>(saved)) throw std::runtime_error("The form must be saved");
  return std::get<SavedLayout>(std::move(saved));
}

SheetReading read(const Form& form, const SavedLayout& saved) {
  const GrayImage photo = form.photo();
  return readSheet(photo.view(), saved);
}

bool isChosen(const Choice& choice, std::size_t option) {
  const auto* chosen = std::get_if<Chosen>(&choice);
  return chosen != nullptr && chosen->option == option;
}

bool wasRejected(const SheetReading& reading, RejectReason reason) {
  const auto* rejected = std::get_if<SheetRejected>(&reading);
  return rejected != nullptr && rejected->reason == reason;
}

void testStates() {
  constexpr int kQuestions = 20;
  Form sheet{kQuestions};
  sheet.shade(0, 2);
  sheet.shade(1, 0);
  sheet.shade(1, 3);
  // Question 3 stays blank.
  sheet.shade(3, 1, 0.12);
  sheet.cross(4, 1);
  sheet.strikeOut(4, 1);
  sheet.cross(5, 0);
  sheet.strikeOut(5, 0);
  sheet.cross(5, 2);
  sheet.fillFrom(6);
  const SheetReading reading = read(sheet, save(Form{kQuestions}));
  const auto* found = std::get_if<SheetRead>(&reading);
  check(found != nullptr, "a filled sheet must be read");
  if (found == nullptr) return;

  const std::vector<Choice>& answers = found->answers;
  check(answers.size() == kQuestions, "each question has one reading");
  check(isChosen(answers[0], 2), "a shaded option is chosen");
  const auto* several = std::get_if<SeveralMarked>(&answers[1]);
  check(several != nullptr && several->options == std::vector<std::size_t>{0, 3}, "two marks are reported with their options");
  check(std::holds_alternative<Blank>(answers[2]), "a question without a mark is blank");
  check(!isChosen(answers[3], 1) && !std::holds_alternative<Blank>(answers[3]), "a very faint mark is unclear, not blank");
  check(std::holds_alternative<Unclear>(answers[4]), "a mark that is taken back is unclear");
  check(isChosen(answers[5], 2) || std::holds_alternative<Unclear>(answers[5]) || std::holds_alternative<SeveralMarked>(answers[5]),
        "a corrected answer is never read as the option that was taken back");
  for (int i = 6; i < kQuestions; ++i) check(isChosen(answers[static_cast<std::size_t>(i)], static_cast<std::size_t>(i % 4)), "question " + std::to_string(i + 1) + " is read");
}

// The sheet that the layout comes from may be filled in, and it counts as a normal scan.
void testFirstSheet() {
  Form sheet{20};
  sheet.fillFrom(0);
  const SheetReading reading = read(sheet, save(sheet));
  const auto* found = std::get_if<SheetRead>(&reading);
  check(found != nullptr, "the first sheet must be read with its own layout");
  if (found == nullptr) return;
  for (std::size_t i = 0; i < found->answers.size(); ++i) check(isChosen(found->answers[i], i % 4), "the first sheet, question " + std::to_string(i + 1));
  const Point expected = sheet.layout().questions[7].options[2].corners[0];
  const Point actual = found->layout.questions[7].options[2].corners[0];
  check(std::hypot(expected.x - actual.x, expected.y - actual.y) < 3, "the boxes come back in the positions of the photo");
}

void testRejections() {
  Form filled{20};
  filled.fillFrom(0);
  const SavedLayout saved = save(filled);
  check(wasRejected(read(Form{15}, saved), RejectReason::kOtherLayout), "a form with fewer questions is rejected");
  Form longer{21};
  longer.fillFrom(3);
  check(wasRejected(read(longer, saved), RejectReason::kOtherLayout), "a form with more questions is rejected");

  const GrayImage photo = filled.photo();
  GrayImageView cut = photo.view();
  cut.height = 900;
  check(wasRejected(readSheet(cut, saved), RejectReason::kSheetCutOff), "a sheet with rows outside the photo is cut off");
  cut.width = 300;
  check(wasRejected(readSheet(cut, saved), RejectReason::kPhotoTooSmall), "a tiny photo is rejected");
  check(wasRejected(readSheet({}, saved), RejectReason::kPhotoTooSmall), "no photo at all is rejected");
  const GrayImage paper = toGray(ColorImage{900, 1270, Color{250, 250, 250}});
  check(std::holds_alternative<SheetRejected>(readSheet(paper.view(), saved)), "empty paper is rejected");
  check(std::holds_alternative<SheetRejected>(readSheet(photo.view(), SavedLayout{})), "an empty layout reads nothing");
  check(std::holds_alternative<SheetRejected>(saveLayout(paper.view(), filled.layout())), "a layout is not saved from empty paper");
  check(std::holds_alternative<SheetRejected>(saveLayout(photo.view(), Layout{})), "a layout without questions is not saved");
}

// Made-up photos in a few conditions. score_readings does the same with many more.
void testPhotos() {
  constexpr std::uint64_t kSeed = 7;
  constexpr int kForm = 5;
  const auto load = [](SetPhoto kind) { return makeSetPhoto(kSeed, kForm, kind); };
  const Sheet first = load(SetPhoto::kFirst);
  const GrayImage firstPhoto = toGray(first.photo);
  const auto saving = saveLayout(firstPhoto.view(), *first.truth.layout);
  if (!std::holds_alternative<SavedLayout>(saving)) return check(false, "the first photo must be saved");
  const SavedLayout& saved = std::get<SavedLayout>(saving);
  constexpr std::array kKinds{SetPhoto::kPhone, SetPhoto::kTurned, SetPhoto::kTilt, SetPhoto::kCutOff, SetPhoto::kOtherPage};
  runInParallel(static_cast<int>(kKinds.size()), [&](int i) {
    const SetPhoto kind = kKinds[static_cast<std::size_t>(i)];
    const std::string name{nameOf(kind)};
    const Sheet sheet = load(kind);
    const GrayImage photo = toGray(sheet.photo);
    const SheetReading reading = readSheet(photo.view(), saved);
    const auto* found = std::get_if<SheetRead>(&reading);
    if (kind == SetPhoto::kCutOff || kind == SetPhoto::kOtherPage) return check(found == nullptr, name + " must be rejected");
    if (found == nullptr) return check(false, name + " must be read");
    int right = 0;
    for (std::size_t q = 0; q < found->answers.size(); ++q) {
      const std::vector<int>& marked = sheet.truth.marks.questions[q].marked;
      const auto* chosen = std::get_if<Chosen>(&found->answers[q]);
      const bool isRight = chosen != nullptr && marked == std::vector{static_cast<int>(chosen->option)};
      const bool isWrong = (chosen != nullptr && !isRight) || (std::holds_alternative<Blank>(found->answers[q]) && !marked.empty());
      check(!isWrong, name + ", question " + std::to_string(q + 1) + " is wrong without a flag");
      right += isRight ? 1 : 0;
    }
    check(2 * right > std::ssize(found->answers), name + " must be read for the most part");
  });
}

}

int main() {
  testStates();
  testFirstSheet();
  testRejections();
  testPhotos();
  return failures == 0 ? 0 : 1;
}
