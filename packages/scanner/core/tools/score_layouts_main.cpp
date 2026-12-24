#include "arguments.hpp"
#include "draw_layout.hpp"
#include "image_file.hpp"
#include "parallel.hpp"
#include "score.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>

using namespace butir::tools;

namespace {

struct Result {
  std::string name;
  std::map<std::string, std::string> tags;
  SheetScore score;
  double milliseconds;

  std::string tag(const std::string& key) const {
    const auto found = tags.find(key);
    return found == tags.end() ? "-" : found->second;
  }
};

using Row = std::vector<std::string>;

enum class Align { kLeft, kRight };

// The first column is always aligned to the left.
void printTable(const std::string& title, const std::vector<Row>& rows, Align align = Align::kRight) {
  std::vector<std::size_t> widths(rows.front().size());
  for (const Row& row : rows) {
    for (std::size_t i = 0; i < row.size(); ++i) widths[i] = std::max(widths[i], row[i].size());
  }
  std::cout << '\n' << title << '\n';
  for (const Row& row : rows) {
    std::string line = "  ";
    for (std::size_t i = 0; i < row.size(); ++i) {
      const std::string pad(widths[i] - row[i].size(), ' ');
      if (i > 0) line += "  ";
      line += i == 0 || align == Align::kLeft ? row[i] + pad : pad + row[i];
    }
    std::cout << line << '\n';
  }
}

std::string percent(int part, int whole) {
  if (whole == 0) return "-";
  char text[32];
  std::snprintf(text, sizeof text, "%.1f%%", 100.0 * part / whole);
  return text;
}

constexpr std::array kOutcomes{Outcome::kRight, Outcome::kRightButUnsure, Outcome::kWrongButFlagged,
                               Outcome::kNotFound, Outcome::kWrongWithoutFlag};

using Results = std::vector<const Result*>;
using Groups = std::map<std::string, Results>;

int countOutcome(const Results& results, Outcome outcome) {
  return static_cast<int>(std::ranges::count(results, outcome, [](const Result* r) { return r->score.outcome; }));
}

Row outcomeRow(const std::string& name, const Results& results) {
  const int all = static_cast<int>(results.size());
  Row row{name, std::to_string(all), percent(countOutcome(results, Outcome::kRight), all)};
  for (const Outcome outcome : kOutcomes) row.push_back(std::to_string(countOutcome(results, outcome)));
  return row;
}

void printOutcomes(const std::string& title, const Groups& groups) {
  std::vector<Row> rows{{"", "sheets", "right %", "right", "right, unsure", "wrong, flagged", "not found", "WRONG, NO FLAG"}};
  for (const auto& [name, results] : groups) rows.push_back(outcomeRow(name, results));
  printTable(title, rows);
}

Groups groupBy(const Results& results, const std::string& tag) {
  Groups groups;
  for (const Result* result : results) groups[result->tag(tag)].push_back(result);
  return groups;
}

void printIdentity(const std::string& title, const Groups& groups) {
  std::vector<Row> rows{{"", "fields", "found", "found %", "missed", "extra", "number grids", "found", "missed", "extra"}};
  for (const auto& [name, results] : groups) {
    IdentityScore sum;
    for (const Result* result : results) {
      const IdentityScore& identity = result->score.identity;
      sum.fieldsFound += identity.fieldsFound;
      sum.fieldsMissed += identity.fieldsMissed;
      sum.fieldsExtra += identity.fieldsExtra;
      sum.gridsFound += identity.gridsFound;
      sum.gridsMissed += identity.gridsMissed;
      sum.gridsExtra += identity.gridsExtra;
    }
    const int fields = sum.fieldsFound + sum.fieldsMissed;
    rows.push_back({name, std::to_string(fields), std::to_string(sum.fieldsFound), percent(sum.fieldsFound, fields),
                    std::to_string(sum.fieldsMissed), std::to_string(sum.fieldsExtra),
                    std::to_string(sum.gridsFound + sum.gridsMissed), std::to_string(sum.gridsFound),
                    std::to_string(sum.gridsMissed), std::to_string(sum.gridsExtra)});
  }
  printTable(title, rows);
}

void printStyleByCondition(const Results& results) {
  const Groups conditions = groupBy(results, "condition");
  Row header{""};
  for (const auto& [condition, unused] : conditions) header.push_back(condition);
  std::vector<Row> rows{header};
  for (const auto& [style, ofStyle] : groupBy(results, "style")) {
    const Groups cells = groupBy(ofStyle, "condition");
    Row row{style};
    for (const auto& [condition, unused] : conditions) {
      const auto cell = cells.find(condition);
      row.push_back(cell == cells.end() ? "-"
                                        : std::to_string(countOutcome(cell->second, Outcome::kRight)) + "/" +
                                              std::to_string(cell->second.size()));
    }
    rows.push_back(row);
  }
  printTable("Sheets that are right, by style and condition", rows);
}

std::filesystem::path layoutPathOf(std::filesystem::path image) { return image.replace_extension(".layout.txt"); }

std::vector<std::filesystem::path> findPhotos(const std::filesystem::path& folder) {
  if (!std::filesystem::is_directory(folder)) throw std::runtime_error("The folder " + folder.string() + " does not exist");
  std::vector<std::filesystem::path> photos;
  std::size_t layouts = 0;
  for (const auto& entry : std::filesystem::directory_iterator{folder}) {
    const std::filesystem::path& path = entry.path();
    if (path.string().ends_with(".layout.txt")) {
      ++layouts;
    } else if (std::filesystem::exists(layoutPathOf(path))) {
      photos.push_back(path);
    }
  }
  if (photos.empty()) throw std::runtime_error("No photo in " + folder.string() + " has a .layout.txt file");
  // Otherwise a lost photo would quietly make the score better.
  if (photos.size() != layouts) throw std::runtime_error("Each .layout.txt file needs exactly one photo with the same name");
  std::ranges::sort(photos);
  return photos;
}

Result scorePhoto(const std::filesystem::path& path, const std::filesystem::path* failures) {
  const LayoutFile truth = readLayoutFile(layoutPathOf(path));
  if (truth.tags.contains(std::string{kScannerTag})) {
    throw std::runtime_error(layoutPathOf(path).string() + " still holds what the scanner found. Correct it, then delete the line that starts with \"tag " +
                             std::string{kScannerTag} + "\"");
  }
  const ColorImage photo = readImage(path);
  if (photo.width != truth.imageWidth || photo.height != truth.imageHeight) {
    throw std::runtime_error(layoutPathOf(path).string() + " is for a photo of another size");
  }
  const GrayImage gray = toGray(photo);
  const auto start = std::chrono::steady_clock::now();
  const auto detection = butir::scanner::detectLayout(gray.view());
  const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;

  Result result{path.filename().string(), truth.tags, scoreSheet(truth, detection), time.count()};
  if (failures != nullptr && !result.score.reason.empty()) {
    Banner banner = describeDetection(detection);
    if (banner.verdict == Verdict::kFound) banner.verdict = Verdict::kNotFound;
    banner.lines.insert(banner.lines.begin(),
                        std::string{describe(result.score.outcome)} + ": " + result.score.reason);
    writeJpeg(*failures / (path.stem().string() + ".failure.jpg"), drawLayout(photo, layoutOf(detection), banner), 85);
  }
  return result;
}

void printReport(const std::vector<Result>& all) {
  Results sheets;
  Results cutOff;
  Results otherPages;
  Results mixed;
  for (const Result& result : all) {
    Results& kind = result.tags.contains("mix")                    ? mixed
                    : result.score.page == PageKind::kReadableSheet ? sheets
                    : result.score.page == PageKind::kCutOffSheet ? cutOff
                                                                  : otherPages;
    kind.push_back(&result);
  }

  if (!sheets.empty()) {
    printOutcomes("ANSWERS: sheets that should be read", {{"all", sheets}});
    printOutcomes("By style", groupBy(sheets, "style"));
    printOutcomes("By condition", groupBy(sheets, "condition"));
    printOutcomes("By marks", groupBy(sheets, "marks"));
    printOutcomes("By number of options", groupBy(sheets, "options"));
    printOutcomes("By number of blocks", groupBy(sheets, "blocks"));
    printStyleByCondition(sheets);
    printIdentity("IDENTITY: writing fields and number grids on the same sheets, scored apart from the answers",
                  {{"all", sheets}});
    const Results sure = [&] {
      Results found;
      std::ranges::copy_if(sheets, std::back_inserter(found), [](const Result* r) { return r->score.outcome == Outcome::kRight; });
      return found;
    }();
    const auto wrongGrid = std::ranges::count_if(sure, [](const Result* r) {
      return r->score.identity.gridsMissed + r->score.identity.gridsExtra > 0;
    });
    std::cout << "\n  WRONG NUMBER GRID, NO FLAG: " << wrongGrid << " of " << sure.size() << " sheets that are right and sure\n";
    printIdentity("Identity by kind of blank", groupBy(sheets, "fields"));
    printIdentity("Identity by condition", groupBy(sheets, "condition"));
  }
  if (!mixed.empty()) {
    printOutcomes("MIXED SHEETS, where not all rows are alike: the scanner cannot read them yet, so a flag is good",
                  groupBy(mixed, "mix"));
  }
  if (!cutOff.empty()) {
    printOutcomes("CUT-OFF SHEETS: a flag or \"not found\" is right", {{"all", cutOff}});
  }
  if (!otherPages.empty()) printOutcomes("PAGES THAT ARE NOT ANSWER SHEETS: \"not found\" is right", groupBy(otherPages, "kind"));

  std::vector<Row> mistakes{{"photo", "outcome", "tags", "reason"}};
  for (const Result& result : all) {
    if (result.score.reason.empty()) continue;
    mistakes.push_back({result.name, std::string{describe(result.score.outcome)},
                        result.tag("style") + " " + result.tag("condition") + " " + result.tag("marks"),
                        result.score.reason});
  }
  if (mistakes.size() > 1) printTable("Sheets that are not right", mistakes, Align::kLeft);

  std::vector<double> times;
  for (const Result& result : all) times.push_back(result.milliseconds);
  std::ranges::sort(times);
  std::printf("\nDetection time with 4 at once on this computer: median %.0f ms, worst %.0f ms\n",
              times[times.size() / 2], times.back());
}

}

int main(int count, char** words) {
  return runProgram([&] {
    constexpr std::array<std::string_view, 1> kOptions{"--save-failures"};
    const Arguments arguments{count, words, kOptions};
    if (arguments.values().size() != 1) throw std::runtime_error("Use: score_layouts <folder> [--save-failures <folder>]");
    const std::vector<std::filesystem::path> photos = findPhotos(arguments.values()[0]);
    std::optional<std::filesystem::path> failures;
    if (const std::string* folder = arguments.option("--save-failures")) {
      failures = *folder;
      std::filesystem::create_directories(*failures);
    }

    std::vector<Result> results(photos.size());
    runInParallel(static_cast<int>(photos.size()), [&](int i) {
      const auto index = static_cast<std::size_t>(i);
      results[index] = scorePhoto(photos[index], failures ? &*failures : nullptr);
    });
    printReport(results);
    std::cout.flush();
    return 0;
  });
}
