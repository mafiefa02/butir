#include "arguments.hpp"
#include "butir/reading.hpp"
#include "draw_layout.hpp"
#include "image_file.hpp"
#include "page.hpp"
#include "parallel.hpp"
#include "report.hpp"
#include "sheet.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>

using namespace butir::tools;
namespace scanner = butir::scanner;
namespace fs = std::filesystem;

namespace {

// How the answers or digits of some sheets came out.
struct Tally {
  int all = 0;
  int certain = 0;
  // Two standing marks, so only a flag is right.
  int doublesFlagged = 0;
  int struckOutFlagged = 0;
  int blanksFlagged = 0;
  int singlesFlagged = 0;
  int wrong = 0;

  int flagged() const { return doublesFlagged + struckOutFlagged + blanksFlagged + singlesFlagged; }
  void add(const Tally& other) {
    all += other.all;
    certain += other.certain;
    doublesFlagged += other.doublesFlagged;
    struckOutFlagged += other.struckOutFlagged;
    blanksFlagged += other.blanksFlagged;
    singlesFlagged += other.singlesFlagged;
    wrong += other.wrong;
  }
};

struct Result {
  std::string name;
  std::string group;
  std::string style{};
  bool mustReject;
  std::optional<scanner::RejectReason> rejected{};
  Tally answers{};
  Tally digits{};
  // The farthest that a box is from its true place, in box widths.
  double worstOffset = 0;
  std::vector<std::string> mistakes{};
  double milliseconds = 0;
};

struct Photo {
  ColorImage color;
  GrayImage gray;
  LayoutFile truth;
};

Photo load(const fs::path& path) {
  ColorImage color = readImage(path);
  GrayImage gray = toGray(color);
  return {std::move(color), std::move(gray), readLayoutFile(fs::path{path}.replace_extension(".layout.txt"))};
}

std::string nameOption(std::size_t option) { return std::string(1, static_cast<char>('A' + option)); }
std::string nameDigit(std::size_t digit) { return std::to_string(digit); }

template <typename Name>
std::string describeMarks(const std::vector<int>& marked, Name name) {
  std::string text;
  for (const int place : marked) text += (text.empty() ? "" : "+") + name(static_cast<std::size_t>(place));
  return text.empty() ? "nothing" : text;
}

// Compares one reading with what was really marked. Returns the mistake, if it has no flag.
template <typename Name>
std::string judge(const scanner::Choice& choice, const std::vector<int>& marked, bool hasStruckOut, Name name, Tally& tally) {
  ++tally.all;
  const auto* chosen = std::get_if<scanner::Chosen>(&choice);
  if (chosen == nullptr && !std::holds_alternative<scanner::Blank>(choice)) {
    ++(marked.size() > 1 ? tally.doublesFlagged
       : hasStruckOut    ? tally.struckOutFlagged
       : marked.empty()  ? tally.blanksFlagged
                         : tally.singlesFlagged);
    return "";
  }
  const std::vector<int> read = chosen ? std::vector{static_cast<int>(chosen->option)} : std::vector<int>{};
  if (read == marked) {
    ++tally.certain;
    return "";
  }
  ++tally.wrong;
  return "read " + describeMarks(read, name) + " instead of " + describeMarks(marked, name);
}

double distance(scanner::Point a, scanner::Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

double offsetOf(const scanner::Box& truth, const scanner::Box& found) {
  double sum = 0;
  for (std::size_t i = 0; i < 4; ++i) sum += distance(truth.corners[i], found.corners[i]) / 4;
  return sum / distance(truth.corners[0], truth.corners[1]);
}

void judgeSheet(const scanner::SheetRead& read, const LayoutFile& truth, Result& result, scanner::Layout& wrongPlaces) {
  const scanner::Layout& layout = *truth.layout;
  for (std::size_t i = 0; i < layout.questions.size(); ++i) {
    const QuestionMarks& marks = truth.marks.questions.at(i);
    const std::string mistake =
        judge(read.answers.at(i), marks.marked, !marks.struckOut.empty(), nameOption, result.answers);
    for (std::size_t option = 0; option < layout.questions[i].options.size(); ++option) {
      result.worstOffset = std::max(
          result.worstOffset, offsetOf(layout.questions[i].options[option], read.layout.questions.at(i).options.at(option)));
    }
    if (mistake.empty()) continue;
    result.mistakes.push_back("question " + std::to_string(layout.questions[i].number) + ": " + mistake);
    wrongPlaces.questions.push_back(read.layout.questions[i]);
  }
  for (std::size_t g = 0; g < layout.numberGrids.size(); ++g) {
    for (std::size_t column = 0; column < layout.numberGrids[g].columns.size(); ++column) {
      const std::string mistake = judge(read.studentNumbers.at(g).at(column), truth.marks.numberGrids.at(g).at(column),
                                        false, nameDigit, result.digits);
      if (mistake.empty()) continue;
      result.mistakes.push_back("digit " + std::to_string(column + 1) + ": " + mistake);
      wrongPlaces.numberGrids.push_back({{read.layout.numberGrids[g].columns[column]}});
    }
  }
  if (result.worstOffset > 0.25) result.mistakes.push_back("a box is off by more than a quarter of its width");
}

class Scorer {
 public:
  explicit Scorer(const fs::path* failures) : failures_{failures} {}

  Result score(const Photo& photo, const scanner::SavedLayout& saved, Result result) const {
    const auto start = std::chrono::steady_clock::now();
    const scanner::SheetReading reading = scanner::readSheet(photo.gray.view(), saved);
    result.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();

    scanner::Layout wrongPlaces;
    std::string problem;
    if (const auto* rejected = std::get_if<scanner::SheetRejected>(&reading)) {
      result.rejected = rejected->reason;
      if (!result.mustReject) problem = "REJECTED: " + std::string{scanner::describe(rejected->reason)};
    } else if (result.mustReject) {
      problem = "READ, BUT IT MUST BE REJECTED";
      result.mistakes.push_back("read, but it must be rejected");
      wrongPlaces = std::get<scanner::SheetRead>(reading).layout;
    } else {
      judgeSheet(std::get<scanner::SheetRead>(reading), photo.truth, result, wrongPlaces);
      if (!result.mistakes.empty()) problem = "WRONG WITHOUT A FLAG";
    }
    if (failures_ != nullptr && !problem.empty()) {
      Banner banner{Verdict::kNotFound, {problem}};
      constexpr std::size_t kMostLines = 12;
      for (std::size_t i = 0; i < std::min(kMostLines, result.mistakes.size()); ++i) banner.lines.push_back(result.mistakes[i]);
      std::string name = result.name;
      std::ranges::replace(name, '/', '-');
      writeJpeg(*failures_ / (name + ".failure.jpg"), drawLayout(photo.color, wrongPlaces, banner), 85);
    }
    return result;
  }

 private:
  const fs::path* failures_;
};

std::vector<Result> scoreForm(const std::vector<fs::path>& forms, std::size_t index, const Scorer& scorer) {
  const fs::path& folder = forms[index];
  const std::string form = folder.filename().string();
  const auto save = [&](const Photo& photo) -> std::optional<scanner::SavedLayout> {
    auto saved = scanner::saveLayout(photo.gray.view(), *photo.truth.layout);
    if (auto* layout = std::get_if<scanner::SavedLayout>(&saved)) return std::move(*layout);
    return std::nullopt;
  };
  const auto pathOf = [&](SetPhoto photo) { return folder / (std::string{nameOf(photo)} + ".jpg"); };

  std::vector<Result> results;
  const Photo first = load(pathOf(SetPhoto::kFirst));
  const std::optional<scanner::SavedLayout> saved = save(first);
  const auto scoreOne = [&](const Photo& photo, const std::optional<scanner::SavedLayout>& layout,
                            const std::string& group, bool mustReject) {
    Result result{.name = form + "/" + group, .group = group, .style = photo.truth.tags.at("style"), .mustReject = mustReject};
    if (!layout) {
      result.rejected = scanner::RejectReason::kPhotoUnclear;
      results.push_back(std::move(result));
      return;
    }
    results.push_back(scorer.score(photo, *layout, std::move(result)));
  };

  scoreOne(first, saved, std::string{nameOf(SetPhoto::kFirst)}, false);
  std::optional<Photo> flat;
  for (const SetPhoto kind : kSetPhotos) {
    if (kind == SetPhoto::kFirst) continue;
    Photo photo = load(pathOf(kind));
    const bool mustReject = kind == SetPhoto::kCutOff || kind == SetPhoto::kShorterVersion || kind == SetPhoto::kOtherPage;
    scoreOne(photo, saved, std::string{nameOf(kind)}, mustReject);
    if (kind == SetPhoto::kFlat) flat = std::move(photo);
    // The other way around: the layout is from the shorter version, and a longer one comes.
    if (kind == SetPhoto::kShorterVersion) scoreOne(*flat, save(photo), "longer-version", true);
  }
  // The styles take turns, so the form that many further has the same style.
  if (forms.size() > kStyles.size()) {
    const fs::path& other = forms[(index + kStyles.size()) % forms.size()];
    scoreOne(load(other / (std::string{nameOf(SetPhoto::kFlat)} + ".jpg")), saved, "other-form", true);
  }
  return results;
}

using Groups = std::vector<std::pair<std::string, std::vector<const Result*>>>;

template <typename Key>
Groups groupBy(const std::vector<Result>& results, bool mustReject, Key key) {
  Groups groups;
  std::vector<const Result*> all;
  for (const Result& result : results) {
    if (result.mustReject != mustReject) continue;
    const std::string& name = key(result);
    auto found = std::ranges::find(groups, name, &Groups::value_type::first);
    if (found == groups.end()) found = groups.insert(groups.end(), {name, {}});
    found->second.push_back(&result);
    all.push_back(&result);
  }
  groups.emplace_back("ALL", all);
  return groups;
}

void printReadings(const std::string& title, const Groups& groups, Tally Result::* tally) {
  std::vector<Row> rows{{"", "sheets", "rejected", "read", "certain, right", "right %", "flagged", "flagged %",
                         "double", "struck out", "blank", "one mark", "WRONG, NO FLAG"}};
  for (const auto& [name, results] : groups) {
    Tally sum;
    int rejected = 0;
    for (const Result* result : results) {
      sum.add(result->*tally);
      rejected += result->rejected ? 1 : 0;
    }
    rows.push_back({name, std::to_string(results.size()), std::to_string(rejected), std::to_string(sum.all),
                    std::to_string(sum.certain), percent(sum.certain, sum.all), std::to_string(sum.flagged()),
                    percent(sum.flagged(), sum.all), std::to_string(sum.doublesFlagged),
                    std::to_string(sum.struckOutFlagged), std::to_string(sum.blanksFlagged),
                    std::to_string(sum.singlesFlagged), std::to_string(sum.wrong)});
  }
  printTable(title, rows);
}

void printRejections(const Groups& groups) {
  std::vector<Row> rows{{"", "photos", "rejected", "READ, NO FLAG"}};
  for (const auto& [name, results] : groups) {
    const auto rejected = std::ranges::count_if(results, [](const Result* result) { return result->rejected.has_value(); });
    rows.push_back({name, std::to_string(results.size()), std::to_string(rejected),
                    std::to_string(std::ssize(results) - rejected)});
  }
  printTable("PHOTOS THAT MUST BE REJECTED", rows);
}

void printReport(const std::vector<Result>& results) {
  const auto byCondition = groupBy(results, false, [](const Result& r) -> const std::string& { return r.group; });
  printReadings("ANSWERS, by condition of the photo", byCondition, &Result::answers);
  printReadings("ANSWERS, by style of the sheet", groupBy(results, false, [](const Result& r) -> const std::string& { return r.style; }),
                &Result::answers);
  printReadings("STUDENT NUMBER, by condition of the photo", byCondition, &Result::digits);
  printRejections(groupBy(results, true, [](const Result& r) -> const std::string& { return r.group; }));

  std::vector<Row> problems{{"photo", "style", "problem"}};
  double worst = 0;
  std::vector<double> times;
  for (const Result& result : results) {
    times.push_back(result.milliseconds);
    worst = std::max(worst, result.worstOffset);
    if (result.rejected && !result.mustReject) {
      problems.push_back({result.name, result.style, "rejected: " + std::string{scanner::describe(*result.rejected)}});
    }
    for (const std::string& mistake : result.mistakes) problems.push_back({result.name, result.style, "WRONG: " + mistake});
  }
  if (problems.size() > 1) printTable("Sheets with a problem", problems, Align::kLeft);
  std::vector<const Result*> unsure;
  for (const Result& result : results) {
    if (result.answers.flagged() > 0) unsure.push_back(&result);
  }
  std::ranges::sort(unsure, std::greater{}, [](const Result* result) { return result->answers.flagged(); });
  std::vector<Row> most{{"photo", "style", "flagged answers"}};
  constexpr std::size_t kMostListed = 15;
  for (std::size_t i = 0; i < std::min(kMostListed, unsure.size()); ++i) {
    most.push_back({unsure[i]->name, unsure[i]->style,
                    std::to_string(unsure[i]->answers.flagged()) + " of " + std::to_string(unsure[i]->answers.all)});
  }
  if (most.size() > 1) printTable("Sheets with the most flagged answers", most, Align::kLeft);
  std::ranges::sort(times);
  std::cout << "\nFlagged answers are split by what the student really did. A double answer must be flagged.\n";
  std::cout.flush();
  std::printf("The worst box of a sheet that was read is %.3f box widths off.\n", worst);
  std::printf("Time to read one photo that is already decoded, with 4 at once: median %.0f ms, worst %.0f ms\n",
              times[times.size() / 2], times.back());
}

}

int main(int count, char** words) {
  return runProgram([&] {
    constexpr std::array<std::string_view, 1> kOptions{"--save-failures"};
    const Arguments arguments{count, words, kOptions};
    if (arguments.values().size() != 1) throw std::runtime_error("Use: score_readings <folder> [--save-failures <folder>]");
    std::vector<fs::path> forms;
    for (const auto& entry : fs::directory_iterator{arguments.values()[0]}) {
      if (entry.is_directory()) forms.push_back(entry.path());
    }
    if (forms.empty()) throw std::runtime_error("No forms in " + arguments.values()[0]);
    std::ranges::sort(forms);
    std::optional<fs::path> failures;
    if (const std::string* folder = arguments.option("--save-failures")) {
      failures = *folder;
      fs::create_directories(*failures);
    }

    const Scorer scorer{failures ? &*failures : nullptr};
    std::vector<std::vector<Result>> byForm(forms.size());
    runInParallel(static_cast<int>(forms.size()), [&](int i) {
      byForm[static_cast<std::size_t>(i)] = scoreForm(forms, static_cast<std::size_t>(i), scorer);
    });
    std::vector<Result> results;
    for (auto& form : byForm) std::ranges::move(form, std::back_inserter(results));
    printReport(results);
    std::cout.flush();
    return 0;
  });
}
