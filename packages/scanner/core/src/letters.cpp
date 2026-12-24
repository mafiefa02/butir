#include "letters.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace butir::scanner {

namespace {

constexpr std::size_t kFewestOptions = 2;
constexpr double kWidestOptionStep = 9;
// A run with less than this share of the evidence of the best one is a coincidence.
constexpr double kWeakRun = 0.15;
// A letter that matches worse than this is no evidence for a column.
constexpr double kReadableLetter = 0.6;
constexpr double kSameFrame = 0.4;
// The step to one more option may differ by this share. The next block starts further away.
constexpr double kEvenOptionStep = 0.1;

class RunBuilder {
 public:
  RunBuilder(const Page& page, LetterPlace place) : page_(page), place_(place) {}

  // Starts from a column that reads `letter` and the next one, and walks to both sides.
  std::optional<LetterRun> build(const Column& first, const Column& second,
                                 std::size_t letter) const {
    LetterRun run{{first, second}, place_, 0, 0, false};
    // The longer column knows more rows.
    if (second.marks.size() > first.marks.size()) {
      run.columns[0] = probeBeside(page_, second, first.x - second.x).column;
    } else {
      run.columns[1] = probeBeside(page_, first, second.x - first.x).column;
    }
    for (std::size_t left = letter; left > 0; --left) {
      const double step = run.columns[1].x - run.columns[0].x;
      Probe probe = probeBeside(page_, run.columns.front(), -step);
      if (probe.filled < kFilledColumn && matchAt(probe.column, place_, left - 1) < kReadableLetter) {
        return std::nullopt;
      }
      run.columns.insert(run.columns.begin(), std::move(probe.column));
    }
    while (run.columns.size() < kMostOptions) {
      const std::size_t count = run.columns.size();
      const double step = run.columns[count - 1].x - run.columns[count - 2].x;
      Probe next = probeBeside(page_, run.columns.back(), step);
      if (!isPrintedAlike(run.columns.front(), next.column)) break;
      const double offset = next.column.x - run.columns.back().x;
      const bool isEven = std::abs(offset - step) <= kEvenOptionStep * step;
      const double match = matchAt(next.column, place_, count);
      if (match >= (isEven ? kReadableLetter : kSureLetter)) {
        run.columns.push_back(std::move(next.column));
        continue;
      }
      // Whatever is printed here on most rows needs an explanation.
      run.openEnd = next.column.plain.has_value();
      if (next.filled < kFilledColumn || !isEven) break;
      Probe afterNext = probeBeside(page_, next.column, step);
      if (matchAt(afterNext.column, place_, count + 1) >= kReadableLetter) {
        run.columns.push_back(std::move(next.column));
        run.columns.push_back(std::move(afterNext.column));
        continue;
      }
      break;
    }
    int readable = 0;
    for (std::size_t i = 0; i < run.columns.size(); ++i) {
      const double match = matchAt(run.columns[i], place_, i);
      run.match += match / static_cast<double>(run.columns.size());
      run.evidence += std::max(0.0, match - kReadableLetter);
      if (match >= kReadableLetter) ++readable;
    }
    if (readable < 2 || readable * 2 < static_cast<int>(run.columns.size())) return std::nullopt;
    run.evidence *= static_cast<double>(run.columns.front().marks.size());
    return run;
  }

 private:
  // The frames of two options look alike, even if the letters differ.
  bool isPrintedAlike(const Column& a, const Column& b) const {
    if (place_ == LetterPlace::kPlain) return true;
    return a.plain && b.plain && correlate(a.plain->shape, b.plain->shape) >= kSameFrame;
  }

  const Page& page_;
  LetterPlace place_;
};

struct Seed {
  std::size_t first;
  std::size_t second;
  std::size_t letter;
  LetterPlace place;
  double evidence;
};

// The numbers of the next block can read a little like one more letter. The number of options
// that at least one block shows clearly holds for the whole sheet.
void agreeOnOptions(std::vector<LetterRun>& runs) {
  double strongest = 0;
  for (const LetterRun& run : runs) strongest = std::max(strongest, run.evidence);
  std::erase_if(runs, [&](const LetterRun& run) { return run.evidence < kWeakRun * strongest; });
  std::size_t options = kMostOptions;
  for (const LetterRun& run : runs) options = std::min(options, run.columns.size());
  for (const LetterRun& run : runs) {
    std::size_t count = run.columns.size();
    while (count > kFewestOptions && matchAt(run.columns[count - 1], run.place, count - 1) < kSureLetter) {
      --count;
    }
    options = std::max(options, count);
  }
  for (LetterRun& run : runs) {
    if (run.columns.size() <= options) continue;
    run.columns.resize(options);
    run.openEnd = true;
  }
}

}

const std::optional<Reading>& readingAt(const Column& column, LetterPlace place) {
  if (place == LetterPlace::kPlain) return column.plain;
  return place == LetterPlace::kFramed ? column.framed : column.header;
}

// How well a column reads as a letter, or 0 if its marks are not one letter.
double matchAt(const Column& column, LetterPlace place, std::size_t letter) {
  const std::optional<Reading>& reading = readingAt(column, place);
  if (letter >= kMostOptions || !reading || reading->sameness < kRepeatedLetter) return 0;
  return reading->matches[letter];
}

Probe locateBeside(const Page& page, const Column& known, double step) {
  Probe probe;
  Column& column = probe.column;
  std::vector<double> offsetsX;
  std::vector<double> offsetsY;
  std::vector<double> widths;
  std::vector<double> heights;
  // Letters differ in width, so only the larger side has to agree.
  const double size = known.size();
  for (const Point& mark : known.marks) {
    const Point place{mark.x + step, mark.y};
    column.marks.push_back(place);
    for (const Mark& other : page.marks) {
      const double dx = other.box.centerX() - place.x;
      const double dy = other.box.centerY() - place.y;
      if (std::abs(dx) > size * kAlignment || std::abs(dy) > size * kAlignment) continue;
      if (!similar(other.size(), size)) continue;
      offsetsX.push_back(dx);
      offsetsY.push_back(dy);
      widths.push_back(other.box.width());
      heights.push_back(other.box.height());
      column.marks.back() = {other.box.centerX(), other.box.centerY()};
      break;
    }
  }
  probe.filled = static_cast<double>(widths.size()) / static_cast<double>(known.marks.size());
  column.width = widths.empty() ? known.width : median(widths);
  column.height = heights.empty() ? known.height : median(heights);
  std::vector<double> xs;
  for (std::size_t i = 0; i < column.marks.size(); ++i) {
    Point& mark = column.marks[i];
    if (mark.x == known.marks[i].x + step && mark.y == known.marks[i].y) {
      mark.x += median(offsetsX);
      mark.y += median(offsetsY);
    }
    xs.push_back(mark.x);
  }
  column.x = median(xs);
  return probe;
}

Probe probeBeside(const Page& page, const Column& known, double step) {
  Probe probe = locateBeside(page, known, step);
  readColumn(page, probe.column);
  return probe;
}

std::vector<LetterRun> findLetterRuns(const Page& page, const std::vector<Column>& columns) {
  std::vector<Seed> seeds;
  for (const LetterPlace place :
       {LetterPlace::kPlain, LetterPlace::kFramed, LetterPlace::kHeader}) {
    for (std::size_t first = 0; first < columns.size(); ++first) {
      const Column& a = columns[first];
      for (std::size_t second = first + 1; second < columns.size(); ++second) {
        const Column& b = columns[second];
        const double step = b.x - a.x;
        if (step > kWidestOptionStep * a.size()) break;
        if (step < a.size() || !shareRows(a, b)) continue;
        const bool skipsColumn = std::any_of(
            columns.begin() + static_cast<std::ptrdiff_t>(first) + 1,
            columns.begin() + static_cast<std::ptrdiff_t>(second), [&](const Column& between) {
              return between.x - a.x > a.size() / 2 && b.x - between.x > a.size() / 2 &&
                     between.marks.size() * 2 >= a.marks.size() && shareRows(a, between);
            });
        if (skipsColumn) break;
        for (std::size_t letter = 0; letter + 1 < kMostOptions; ++letter) {
          const double weaker = std::min(matchAt(a, place, letter), matchAt(b, place, letter + 1));
          if (weaker < kReadableLetter) continue;
          if (correlate(readingAt(a, place)->shape, readingAt(b, place)->shape) > kSameShape) continue;
          const auto rows = static_cast<double>(std::min(a.marks.size(), b.marks.size()));
          seeds.push_back({first, second, letter, place, (weaker - kReadableLetter) * rows});
        }
      }
    }
  }
  std::stable_sort(seeds.begin(), seeds.end(),
                   [](const Seed& a, const Seed& b) { return a.evidence > b.evidence; });

  std::vector<LetterRun> runs;
  const auto isTaken = [&](const Column& column) {
    return std::any_of(runs.begin(), runs.end(), [&](const LetterRun& run) {
      const double margin = column.size() / 2;
      return column.x > run.columns.front().x - margin && column.x < run.columns.back().x + margin &&
             shareRows(run.columns.front(), column);
    });
  };
  for (const Seed& seed : seeds) {
    if (isTaken(columns[seed.first]) || isTaken(columns[seed.second])) continue;
    std::optional<LetterRun> run =
        RunBuilder{page, seed.place}.build(columns[seed.first], columns[seed.second], seed.letter);
    if (run && run->columns.size() >= kFewestOptions) runs.push_back(std::move(*run));
  }
  agreeOnOptions(runs);
  return runs;
}

}
