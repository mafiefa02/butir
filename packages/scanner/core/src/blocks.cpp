#include "blocks.hpp"

#include "columns.hpp"
#include "letters.hpp"
#include "rows.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace butir::scanner {

namespace {

// Pen marks can hide most of one column if the others are clear.
constexpr double kSparseColumn = 0.2;
// A letter that looks at least this much like the same letter elsewhere on the sheet.
constexpr double kSameLetter = 0.6;
// The next block starts at most this many option steps after the last option, if its
// numbers stand where one more option would be.
constexpr double kNextBlock = 3.5;

bool isOnBlock(const Block& block, Point place) {
  return std::any_of(block.rows.begin(), block.rows.end(), [&](const Row& row) {
    return std::any_of(row.cells.begin(), row.cells.end(), [&](const Cell& cell) {
      return std::abs(cell.center.x - place.x) < block.boxWidth / 2 &&
             std::abs(cell.center.y - place.y) < block.boxHeight / 2;
    });
  });
}

bool isOnAnyBlock(const std::vector<Block>& blocks, Point place) {
  return std::any_of(blocks.begin(), blocks.end(),
                     [&](const Block& block) { return isOnBlock(block, place); });
}

// All blocks of a sheet are printed alike. With one block known well, the others can be
// recognized from less, such as a last block with a single row.
class LikenessSearch {
 public:
  LikenessSearch(const Page& page, const LetterRun& model) : page_(page), model_(model) {}

  std::vector<LetterRun> find(const std::vector<Column>& columns,
                              const std::vector<Block>& known) const {
    std::vector<Start> starts;
    for (const Column& column : columns) {
      if (!similar(column.size(), model_.columns.front().size())) continue;
      starts.push_back({&column, likelyOption(column)});
    }
    std::stable_sort(starts.begin(), starts.end(), [](const Start& a, const Start& b) {
      return a.column->marks.size() > b.column->marks.size();
    });
    std::vector<LetterRun> runs;
    for (const Start& start : starts) consider(*start.column, start.option, known, runs);
    for (const Mark& mark : page_.marks) {
      if (!similar(mark.size(), model_.columns.front().size())) continue;
      Column single;
      single.marks.push_back({mark.box.centerX(), mark.box.centerY()});
      single.x = mark.box.centerX();
      single.width = mark.box.width();
      single.height = mark.box.height();
      if (countNeighbours(single) + 2 < model_.columns.size()) continue;
      readColumn(page_, single);
      consider(single, likelyOption(single), known, runs);
    }
    return runs;
  }

 private:
  struct Start {
    const Column* column;
    std::size_t option;
  };

  double step() const { return model_.columns[1].x - model_.columns[0].x; }

  std::size_t countNeighbours(const Column& start) const {
    std::size_t count = 0;
    const auto options = static_cast<int>(model_.columns.size());
    for (int i = 1 - options; i < options; ++i) {
      if (i == 0) continue;
      const Point place{start.x + i * step(), start.marks.front().y};
      const bool found = std::any_of(page_.marks.begin(), page_.marks.end(), [&](const Mark& mark) {
        return similar(mark.size(), start.size()) &&
               std::abs(mark.box.centerX() - place.x) < start.size() * 2 * kAlignment &&
               std::abs(mark.box.centerY() - place.y) < start.size() * kAlignment;
      });
      if (found) ++count;
    }
    return count;
  }

  static bool overlaps(const std::vector<LetterRun>& runs, Point place) {
    return std::any_of(runs.begin(), runs.end(), [&](const LetterRun& run) {
      const double margin = run.columns.front().size();
      return place.x > run.columns.front().x - margin && place.x < run.columns.back().x + margin &&
             place.y > run.columns.front().marks.front().y - margin &&
             place.y < run.columns.front().marks.back().y + margin;
    });
  }

  // Which option a column shows, or the first one if it is not clear.
  std::size_t likelyOption(const Column& column) const {
    const std::optional<Reading>& reading = readingAt(column, model_.place);
    if (!reading || reading->sameness < kRepeatedLetter) return 0;
    std::size_t best = 0;
    double bestLikeness = kSureLetter;
    for (std::size_t i = 0; i < model_.columns.size(); ++i) {
      const std::optional<Reading>& wanted = readingAt(model_.columns[i], model_.place);
      if (!wanted) continue;
      const double likeness = correlate(reading->shape, wanted->shape);
      if (likeness <= bestLikeness) continue;
      best = i;
      bestLikeness = likeness;
    }
    return best;
  }

  void consider(const Column& start, std::size_t option, const std::vector<Block>& known,
                std::vector<LetterRun>& runs) const {
    const Point middle = start.marks[start.marks.size() / 2];
    if (isOnAnyBlock(known, middle) || overlaps(runs, middle)) return;
    LetterRun run{{start}, model_.place, 0, 0, false};
    double filled = 1;
    // In a single row, a pen mark can hide one option completely.
    int hidden = start.marks.size() == 1 && model_.columns.size() > 2 ? 1 : 0;
    const auto stepBeside = [&](std::size_t a, std::size_t b) {
      return run.columns.size() == 1 ? step() : run.columns[b].x - run.columns[a].x;
    };
    for (std::size_t i = 0; i < option; ++i) {
      Probe probe = locateBeside(page_, run.columns.front(), -stepBeside(0, 1));
      if (probe.filled < kSparseColumn && hidden-- <= 0) return;
      filled += probe.filled;
      run.columns.insert(run.columns.begin(), std::move(probe.column));
    }
    while (run.columns.size() < model_.columns.size()) {
      const std::size_t last = run.columns.size() - 1;
      Probe probe = locateBeside(page_, run.columns.back(), stepBeside(last - 1, last));
      if (probe.filled < kSparseColumn && hidden-- <= 0) return;
      filled += probe.filled;
      run.columns.push_back(std::move(probe.column));
    }
    if (filled < kFilledColumn * static_cast<double>(run.columns.size())) return;
    if (isOnAnyBlock(known, run.columns.front().marks[start.marks.size() / 2]) ||
        isOnAnyBlock(known, run.columns.back().marks[start.marks.size() / 2])) {
      return;
    }
    for (std::size_t i = 0; i < run.columns.size(); ++i) {
      if (i != option) readColumn(page_, run.columns[i]);
    }
    if (looksLikeModel(run)) runs.push_back(std::move(run));
  }

  bool looksLikeModel(LetterRun& run) const {
    if (std::any_of(run.columns.begin(), run.columns.end(),
                    [](const Column& column) { return !column.plain; })) {
      return false;
    }
    const std::size_t count = run.columns.size();
    if (model_.place == LetterPlace::kHeader) {
      // Empty bubbles all look alike, so there must be exactly as many as in the model.
      const double step = run.columns[1].x - run.columns[0].x;
      const auto isBubble = [&](const Probe& probe) {
        return probe.filled >= kFilledColumn && probe.column.plain &&
               correlate(probe.column.plain->shape, model_.columns[0].plain->shape) >= kSameShape;
      };
      if (isBubble(probeBeside(page_, run.columns.front(), -step))) return false;
      if (isBubble(probeBeside(page_, run.columns.back(), step))) return false;
      run.match = model_.match;
      return std::none_of(run.columns.begin(), run.columns.end(), [](const Column& column) {
        return column.framed && column.framed->sameness >= kRepeatedLetter;
      });
    }
    const auto likeness = [&](std::size_t column, std::size_t letter) {
      const std::optional<Reading>& reading = readingAt(run.columns[column], model_.place);
      const std::optional<Reading>& wanted = readingAt(model_.columns[letter], model_.place);
      return reading && wanted ? correlate(reading->shape, wanted->shape) : 0;
    };
    std::size_t alike = 0;
    double toLeft = 0;
    double toRight = 0;
    for (std::size_t i = 0; i < count; ++i) {
      run.match += likeness(i, i) / static_cast<double>(count);
      if (likeness(i, i) >= kSameLetter) ++alike;
      if (i > 0) toLeft += likeness(i, i - 1) / static_cast<double>(count - 1);
      if (i + 1 < count) toRight += likeness(i, i + 1) / static_cast<double>(count - 1);
    }
    // B, C, D, E must not pass for A, B, C, D.
    if (run.match < std::max(toLeft, toRight)) return false;
    if (run.columns.front().marks.size() > 2) return alike * 2 > count;
    return count > 2 ? alike + 1 >= count : alike == count;
  }

  const Page& page_;
  const LetterRun& model_;
};

// One or two rows above or below a larger block, but out of line with it, are something else.
void dropMisplaced(std::vector<Block>& blocks) {
  const auto isMisplaced = [&](const Block& block) {
    if (block.rows.size() > 2) return false;
    const double left = block.rows.front().cells.front().center.x;
    const double right = block.rows.front().cells.back().center.x;
    return std::any_of(blocks.begin(), blocks.end(), [&](const Block& other) {
      const double otherLeft = other.rows.front().cells.front().center.x;
      const double otherRight = other.rows.front().cells.back().center.x;
      return other.rows.size() > 2 && left < otherRight && right > otherLeft &&
             std::abs(left - otherLeft) > other.boxWidth / 2;
    });
  };
  std::vector<Block> kept;
  for (const Block& block : blocks) {
    if (!isMisplaced(block)) kept.push_back(block);
  }
  blocks = std::move(kept);
}

}

AnswerBlocks findBlocks(const Page& page, double leastEvidence) {
  std::vector<Column> columns = findColumns(page);
  for (Column& column : columns) readColumn(page, column);
  const std::vector<LetterRun> runs = findLetterRuns(page, columns);
  double evidence = 0;
  for (const LetterRun& run : runs) evidence += run.evidence;
  if (evidence <= leastEvidence) return {};
  std::vector<Block> blocks;
  const LetterRun* model = nullptr;
  for (const LetterRun& run : runs) {
    if (model == nullptr || std::pair{run.columns.size(), run.evidence} >
                                std::pair{model->columns.size(), model->evidence}) {
      model = &run;
    }
  }
  if (model == nullptr) return {};
  const Block modelBlock = buildBlock(page, *model, 0);
  const auto add = [&](const LetterRun& run) {
    Block block = buildBlock(page, run, modelBlock.rowStep);
    if (!similar(block.boxHeight, modelBlock.boxHeight)) return;
    std::erase_if(block.rows, [&](const Row& row) {
      return isOnAnyBlock(blocks, row.cells.front().center) ||
             isOnAnyBlock(blocks, row.cells.back().center);
    });
    if (!block.rows.empty()) blocks.push_back(std::move(block));
  };
  blocks.push_back(modelBlock);
  // A run with another number of options probably missed some. The search may do better.
  for (const LetterRun& run : runs) {
    if (&run == model) continue;
    if (run.columns.size() == model->columns.size()) {
      add(run);
    } else {
      columns.push_back(run.columns.front());
    }
  }
  const LikenessSearch search{page, *model};
  for (const LetterRun& run : search.find(columns, blocks)) add(run);
  for (const LetterRun& run : runs) {
    if (run.columns.size() != model->columns.size()) add(run);
  }
  dropMisplaced(blocks);
  // The numbers of the next block explain what stands right of the last option.
  for (Block& block : blocks) {
    const double end = block.rows.front().cells.back().center.x;
    if (std::any_of(blocks.begin(), blocks.end(), [&](const Block& other) {
          const double gap = other.rows.front().cells.front().center.x - end;
          return gap > block.optionStep && gap < kNextBlock * block.optionStep;
        })) {
      block.openEnd = false;
    }
  }
  return {std::move(blocks), evidence};
}

}
