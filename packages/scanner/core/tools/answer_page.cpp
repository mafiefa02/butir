#include "marks.hpp"
#include "page.hpp"
#include "page_writer.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace butir::tools {

namespace {

using namespace std::string_view_literals;
using scanner::Box;

constexpr std::array kLabels{"Nama"sv,           "Kelas"sv,          "No. Absen"sv,
                             "Mata Pelajaran"sv, "Hari / Tanggal"sv, "Nilai"sv};

Box boxAround(Point centre, double side) {
  const double half = side / 2;
  return {{Point{centre.x - half, centre.y - half}, Point{centre.x + half, centre.y - half},
           Point{centre.x + half, centre.y + half}, Point{centre.x - half, centre.y + half}}};
}

Box boxBetween(Point topLeft, Point bottomRight) {
  return {{topLeft, Point{bottomRight.x, topLeft.y}, bottomRight, Point{topLeft.x, bottomRight.y}}};
}

// How one option looks on this sheet.
struct OptionPrint {
  enum class Frame { kCircle, kSquare, kNone };
  Frame frame;
  bool hasLetter;
  double letterSize;
  // The width of the bubble or square, or the height of a plain letter.
  double size;
  double lineWidth;

  // How far a mark on the option should reach.
  double markSize() const { return frame == Frame::kNone ? size * 1.5 : size; }
};

struct Block {
  int rows;
  double optionPitch;
  double rowPitch;
};

// The size of the whole answer grid. All widths are in page pixels.
struct Grid {
  int optionCount;
  // Across means that the first row is 1 2 3. Down means that the first block is 1 2 3.
  bool numberedAcross;
  std::vector<Block> blocks;
  double numberWidth;
  double blockGap;
  double startX;
  // Rows between wider gaps, or 0 for even rows.
  int rowsPerGroup;
  double groupGap;
  double headerHeight;

  double blockWidth(const Block& block) const { return numberWidth + optionCount * block.optionPitch; }
  double blockHeight(const Block& block) const {
    const int gaps = rowsPerGroup > 0 ? (block.rows - 1) / rowsPerGroup : 0;
    return headerHeight + block.rows * block.rowPitch + gaps * groupGap;
  }
};

class AnswerPage {
 public:
  AnswerPage(Style style, Mix mix, bool filled, Version version, Random& random, Random& pen)
      : style_{style},
        mix_{mix},
        version_{version},
        random_{random},
        penRandom_{pen},
        page_{random},
        option_{chooseOptionPrint()} {
    const double blanks = random.uniform(0, 1);
    blanks_ = blanks < 0.55 ? Blanks::kDots : blanks < 0.8 ? Blanks::kLine : Blanks::kTable;
    fieldPitch_ = std::max(page_.textSize * 1.35, mm(random.uniform(5.5, 9)));
    if (!filled) return;
    pen_ = choosePen(pen);
    const double mark = pen.uniform(0, 1);
    if (option_.frame == OptionPrint::Frame::kNone) {
      mark_ = mark < 0.65 ? Mark::kCross : mark < 0.85 ? Mark::kSlash : Mark::kCircle;
    } else {
      mark_ = mark < 0.6 ? Mark::kShade : mark < 0.92 ? Mark::kCross : Mark::kSlash;
    }
  }

  Page draw() {
    const bool hasGrid = random_.chance(style_ == Style::kLetters || style_ == Style::kTable ? 0.08 : 0.35);
    double y = drawFrame();
    if (!hasGrid && random_.chance(0.3)) {
      y = drawFields(page_.width() * 0.55, page_.right, y, random_.integer(2, 3));
      y = page_.writeHeading(y, "LEMBAR JAWABAN");
    } else {
      y = page_.writeHeading(y, "LEMBAR JAWABAN");
      y = drawIdentity(y, hasGrid);
    }
    if (random_.chance(0.5)) {
      y += page_.textSize * 1.4;
      if (random_.chance(0.5)) {
        page_.writeBold({page_.left, y}, "Petunjuk:");
        y += page_.textSize * 1.25;
      }
      y = page_.writeParagraph(page_.left, page_.right, y, random_.integer(1, 3)) - page_.textSize;
    }
    if (random_.chance(0.5)) {
      y += page_.textSize * 1.6;
      page_.writeBold({page_.left, y}, random_.pick(std::array{"I. Pilihan Ganda"sv, "A. PILIHAN GANDA"sv}));
    }
    y += mm(random_.uniform(3, 7));

    const bool hasEssay = random_.chance(0.3);
    const double bottom = page_.height() - mm(14);
    const Grid grid = chooseGrid(bottom - y - (hasEssay ? mm(38) : 0) - (mix_ == Mix::kSecondSection ? mm(60) : 0));
    y = drawGrid(grid, y);
    if (mix_ == Mix::kSecondSection) y = drawSecondSection(grid, y);
    if (hasEssay) {
      y += mm(5) + page_.textSize;
      page_.writeBold({page_.left, y}, random_.pick(std::array{"II. Uraian"sv, "B. URAIAN"sv, "URAIAN :"sv}));
      page_.writeEssay(y + mm(1), std::min(bottom, y + mm(random_.uniform(30, 130))));
    }

    tags_["fields"] = blanks_ == Blanks::kDots ? "dots" : blanks_ == Blanks::kLine ? "line" : "table";
    tags_["options"] = std::to_string(grid.optionCount);
    tags_["blocks"] = std::to_string(grid.blocks.size());
    tags_["marks"] = pen_ ? "filled" : "blank";
    return {std::move(page_.image), std::move(tags_), std::move(layout_), std::move(marks_)};
  }

 private:
  OptionPrint chooseOptionPrint() {
    const double lineWidth = mm(random_.uniform(0.2, 0.4));
    const auto framed = [&](OptionPrint::Frame frame, bool hasLetter) -> OptionPrint {
      const double letterSize = points(random_.uniform(9, 10.5));
      const double size = page_.typeface.regular->capHeight(letterSize) * random_.uniform(1.85, 2.4);
      return {frame, hasLetter, letterSize, size, lineWidth};
    };
    switch (style_) {
      case Style::kBubbles: return framed(OptionPrint::Frame::kCircle, true);
      case Style::kEmptyBubbles: return framed(OptionPrint::Frame::kCircle, false);
      case Style::kSquares: return framed(OptionPrint::Frame::kSquare, true);
      case Style::kLetters:
      case Style::kTable: break;
    }
    const double letterSize = points(random_.uniform(9, 13));
    return {OptionPrint::Frame::kNone, true, letterSize, page_.typeface.regular->capHeight(letterSize), lineWidth};
  }

  // The border and the corner squares, on the sheets that have them. Returns the top of
  // the free space.
  double drawFrame() {
    double top = mm(random_.uniform(9, 15));
    if (random_.chance(0.2)) {
      const double side = mm(random_.uniform(4, 6));
      const double inset = mm(random_.uniform(5, 8));
      for (const double x : {inset, page_.width() - inset - side}) {
        for (const double y : {inset, page_.height() - inset - side}) {
          page_.canvas.fillRect({x, y}, {x + side, y + side}, page_.ink);
        }
      }
      top = std::max(top, inset + side + mm(1));
    } else if (random_.chance(0.15)) {
      const double inset = mm(random_.uniform(6, 9));
      page_.canvas.strokeRect({inset, inset}, {page_.width() - inset, page_.height() - inset},
                              mm(random_.uniform(0.3, 0.8)), page_.ink);
      top = std::max(top, inset + mm(3));
    }
    return top;
  }

  double drawIdentity(double top, bool hasGrid) {
    const int count = random_.integer(2, static_cast<int>(kLabels.size()));
    if (hasGrid) {
      const int columns = random_.integer(2, 10);
      const double pitch = option_.frame == OptionPrint::Frame::kNone ? mm(5.2) : option_.size * 1.2;
      const double gridWidth = columns * pitch;
      const bool gridOnRight = random_.chance(0.7);
      const double gridLeft = gridOnRight ? page_.right - gridWidth : page_.left;
      const double gridBottom = drawNumberGrid(gridLeft, top, columns, pitch);
      const double fieldsLeft = gridOnRight ? page_.left : page_.left + gridWidth + mm(8);
      const double fieldsRight = gridOnRight ? page_.right - gridWidth - mm(8) : page_.right;
      return std::max(gridBottom, drawFields(fieldsLeft, fieldsRight, top, count));
    }
    const double place = random_.uniform(0, 1);
    if (place < 0.35 && count >= 4) {
      const double middle = page_.width() / 2;
      const double first = drawFields(page_.left, middle - mm(4), top, (count + 1) / 2);
      const double second = drawFields(middle + mm(4), page_.right, top, count / 2);
      return std::max(first, second);
    }
    if (place < 0.85) {
      return drawFields(page_.left, page_.left + (page_.right - page_.left) * random_.uniform(0.55, 1), top, count);
    }
    return drawFields(page_.width() * 0.5, page_.right, top, count);
  }

  // Labels with blanks to write in. Continues with the labels that are not used yet.
  double drawFields(double from, double to, double top, int count) {
    const std::span labels = std::span{kLabels}.subspan(static_cast<std::size_t>(labelsUsed_),
                                                          static_cast<std::size_t>(count));
    labelsUsed_ += count;

    double labelWidth = 0;
    for (const auto label : labels) labelWidth = std::max(labelWidth, page_.textWidth(label));
    const double colon = from + labelWidth + mm(random_.uniform(2, 5));
    const bool unevenEnds = random_.chance(0.3);

    double y = top + mm(1);
    for (const auto label : labels) {
      const double bottom = y + fieldPitch_;
      if (blanks_ == Blanks::kTable) {
        const double baseline = (y + bottom + page_.capHeight()) / 2;
        page_.write({from + mm(1.2), baseline}, label);
        page_.canvas.strokeRect({from, y}, {colon, bottom}, mm(0.25), page_.ink);
        page_.canvas.strokeRect({colon, y}, {to, bottom}, mm(0.25), page_.ink);
        addField({colon, y}, {to, bottom}, label);
      } else {
        const double baseline = bottom - mm(1);
        page_.write({from, baseline}, label);
        page_.write({colon, baseline}, ":");
        const double start = colon + mm(2.5);
        const double end = unevenEnds ? std::lerp(start, to, random_.uniform(0.65, 1)) : to;
        page_.drawLeader(blanks_ == Blanks::kDots ? Leader::kDots : Leader::kLine, start, end, baseline);
        addField({start, baseline - fieldPitch_ * 0.85}, {end, baseline}, label);
      }
      y = bottom;
    }
    return y;
  }

  void addField(Point topLeft, Point bottomRight, std::string_view label) {
    layout_.writingFields.push_back({boxBetween(topLeft, bottomRight)});
    if (!pen_ || label == "Nilai") return;
    std::string value;
    if (label == "Nama") {
      value = makeName(penRandom_);
    } else if (label == "Kelas") {
      value = penRandom_.pick(std::array{"VII B", "IX A", "5", "X IPA 2", "XI TKJ 1"});
    } else if (label == "No. Absen") {
      value = std::to_string(penRandom_.integer(1, 38));
    } else if (label == "Mata Pelajaran") {
      value = penRandom_.pick(std::array{"Matematika", "IPA", "B. Indonesia", "PKn", "IPS"});
    } else {
      value = makeDate(penRandom_);
    }
    const double size = points(penRandom_.uniform(13, 17));
    const double start = topLeft.x + mm(penRandom_.uniform(1.5, 5));
    writeByHand(page_.canvas, *pen_, {start, bottomRight.y - mm(penRandom_.uniform(0, 1.2))}, size, value, penRandom_);
  }

  double drawNumberGrid(double left, double top, int columns, double pitch) {
    const double right = left + columns * pitch;
    double y = top + page_.textSize;
    page_.writeCentred((left + right) / 2, y, columns >= 5 ? "NOMOR PESERTA" : "NOMOR", *page_.typeface.bold,
                       std::min(page_.textSize, pitch * columns / 5));
    y += mm(1.5);
    // The empty boxes above, for the number in handwriting.
    for (int column = 0; column < columns; ++column) {
      page_.canvas.strokeRect({left + column * pitch, y}, {left + (column + 1) * pitch, y + pitch * 1.2},
                              mm(0.25), page_.ink);
    }
    const double boxBottom = y + pitch * 1.2;
    y = boxBottom + mm(1);

    OptionPrint digitPrint = option_;
    if (digitPrint.frame == OptionPrint::Frame::kNone) {
      digitPrint.frame = random_.chance(0.5) ? OptionPrint::Frame::kCircle : OptionPrint::Frame::kSquare;
      digitPrint.letterSize = points(9);
      digitPrint.size = mm(4.3);
    }
    digitPrint.hasLetter = true;

    scanner::NumberGrid grid;
    std::vector<std::vector<int>> digits(static_cast<std::size_t>(columns));
    for (int column = 0; column < columns; ++column) {
      const double x = left + (column + 0.5) * pitch;
      const int digit = penRandom_.integer(0, 9);
      std::array<Box, 10> boxes{};
      for (int row = 0; row < 10; ++row) {
        const Point centre{x, y + (row + 0.5) * pitch};
        boxes[static_cast<std::size_t>(row)] = printOption(digitPrint, centre, static_cast<char>('0' + row));
      }
      if (pen_) {
        digits[static_cast<std::size_t>(column)].push_back(digit);
        drawMark(page_.canvas, *pen_, Mark::kShade, {x, y + (digit + 0.5) * pitch}, digitPrint.size,
                 penRandom_);
        writeByHand(page_.canvas, *pen_, {x - pitch * 0.2, boxBottom - pitch * 0.2}, pitch,
                    std::to_string(digit), penRandom_);
      }
      grid.columns.push_back(boxes);
    }
    layout_.numberGrids.push_back(std::move(grid));
    marks_.numberGrids.push_back(std::move(digits));
    tags_["grid-columns"] = std::to_string(columns);
    return y + 10 * pitch;
  }

  // Prints one option with its centre at `centre` and returns its true box.
  Box printOption(const OptionPrint& print, Point centre, char letter) {
    const Font& font = *page_.typeface.regular;
    if (print.hasLetter) {
      page_.canvas.text(font, print.letterSize,
                        {centre.x - font.inkCentre(letter, print.letterSize),
                         centre.y + font.capHeight(print.letterSize) / 2},
                        {&letter, 1}, page_.ink);
    }
    const double half = (print.size - print.lineWidth) / 2;
    switch (print.frame) {
      case OptionPrint::Frame::kCircle:
        page_.canvas.strokeCircle(centre, half, print.lineWidth, page_.ink);
        return boxAround(centre, print.size);
      case OptionPrint::Frame::kSquare:
        page_.canvas.strokeRect({centre.x - half, centre.y - half}, {centre.x + half, centre.y + half},
                                print.lineWidth, page_.ink);
        return boxAround(centre, print.size);
      case OptionPrint::Frame::kNone:
        break;
    }
    return boxAround(centre, 1.6 * print.size);
  }

  int chooseOptionCount() {
    const double kind = random_.uniform(0, 1);
    return kind < 0.05 ? 2 : kind < 0.15 ? 3 : kind < 0.55 ? 4 : kind < 0.93 ? 5 : 6;
  }

  // Picks how many questions, options and blocks there are, so that they fit.
  Grid chooseGrid(double freeHeight) {
    const bool isTable = style_ == Style::kTable;
    const bool isFramed = option_.frame != OptionPrint::Frame::kNone;
    const double minimumRow = isTable ? std::max(mm(5), option_.size * 1.8) : option_.size * (isFramed ? 1.12 : 1.9);
    const double maximumRow = isTable ? mm(13) : minimumRow * 2.1;
    const double minimumOption = option_.size * (isFramed ? 1.15 : 2.4);
    const double maximumOption = isFramed ? option_.size * 1.8 : option_.size * 4;
    const double minimumGap = mm(4);
    const double freeWidth = page_.right - page_.left;

    Grid grid{};
    grid.numberWidth = page_.textWidth("100.") + mm(isTable ? 2 : 3);
    grid.optionCount = chooseOptionCount();
    if (mix_ == Mix::kFewerOptions) grid.optionCount = std::max(4, grid.optionCount);
    if (style_ == Style::kEmptyBubbles || (isTable && random_.chance(0.3))) grid.headerHeight = mm(6);
    if (!isTable && random_.chance(0.25)) grid.rowsPerGroup = random_.chance(0.6) ? 5 : 10;

    constexpr std::array kQuestionCounts{10, 15, 20, 20, 25, 25, 30, 30, 35, 40,
                                         40, 40, 45, 50, 50, 50, 60, 75, 80, 100};
    int questions = random_.pick(kQuestionCounts);
    if (random_.chance(0.1)) questions = random_.integer(10, 60);
    const auto blockCountsThatFit = [&] {
      std::vector<int> counts;
      for (int blocks = 1; blocks <= 5; ++blocks) {
        const int rows = (questions + blocks - 1) / blocks;
        if ((blocks - 1) * rows >= questions) continue;
        const double needsWidth =
            blocks * (grid.numberWidth + grid.optionCount * minimumOption * 1.04) + (blocks - 1) * minimumGap;
        const double needsHeight = grid.headerHeight + rows * minimumRow * 1.03 + minimumRow;
        if (needsWidth <= freeWidth && needsHeight <= freeHeight) counts.push_back(blocks);
      }
      return counts;
    };
    std::vector<int> choices = blockCountsThatFit();
    while (choices.empty()) {
      if (questions <= 10) throw std::logic_error("The answer grid does not fit on the page");
      questions = std::max(10, questions - 5);
      choices = blockCountsThatFit();
    }

    const int blockCount = random_.pick(choices);
    const int rows = (questions + blockCount - 1) / blockCount;
    const double widest =
        ((freeWidth - (blockCount - 1) * minimumGap) / blockCount - grid.numberWidth) / grid.optionCount / 1.04;
    const double tallest = (freeHeight - grid.headerHeight - minimumRow) / rows / 1.03;
    const double optionPitch = random_.uniform(minimumOption, std::min(maximumOption, widest));
    const double rowPitch = random_.uniform(minimumRow, std::min(maximumRow, tallest));
    if (grid.rowsPerGroup > 0) {
      const int gaps = (rows - 1) / grid.rowsPerGroup;
      const double spare = freeHeight - grid.headerHeight - rows * rowPitch * 1.03;
      grid.groupGap = std::min(rowPitch * random_.uniform(0.4, 0.9), gaps > 0 ? spare / gaps : 0);
    }

    grid.numberedAcross = blockCount > 1 && random_.chance(0.08);
    // Rows that are numbered across must line up.
    const bool uneven = !grid.numberedAcross && random_.chance(0.4);
    double used = 0;
    for (int i = 0; i < blockCount; ++i) {
      const int blockRows = grid.numberedAcross ? (questions - i + blockCount - 1) / blockCount
                                                : std::min(rows, questions - i * rows);
      Block block{blockRows, optionPitch, rowPitch};
      if (uneven) {
        block.optionPitch *= random_.uniform(0.96, 1.04);
        block.rowPitch *= random_.uniform(0.97, 1.03);
      }
      used += grid.blockWidth(block);
      grid.blocks.push_back(block);
    }
    if (blockCount > 1) {
      // Some tables have blocks that touch.
      const double widestGap = std::min(mm(24), (freeWidth - used) / (blockCount - 1));
      grid.blockGap = isTable && random_.chance(0.12) ? 0 : random_.uniform(std::min(minimumGap, widestGap), widestGap);
    }
    const double spare = freeWidth - used - (blockCount - 1) * grid.blockGap;
    grid.startX = page_.left + (random_.chance(0.5) ? spare / 2 : 0);
    if (version_ == Version::kShorter) dropQuestions(grid);
    return grid;
  }

  // The same form for an exam with fewer questions.
  static void dropQuestions(Grid& grid) {
    constexpr int kDropped = 5;
    if (grid.numberedAcross) {
      for (Block& block : grid.blocks) --block.rows;
    } else if (grid.blocks.back().rows > 1) {
      grid.blocks.back().rows -= std::min(kDropped, grid.blocks.back().rows - 1);
    } else {
      grid.blocks.pop_back();
    }
  }

  double drawGrid(const Grid& grid, double top) {
    tags_["order"] = grid.numberedAcross ? "across" : "down";
    const NumberPrint numbers{
        .font = random_.chance(0.4) ? page_.typeface.bold : page_.typeface.regular,
        .period = random_.chance(style_ == Style::kTable ? 0.25 : 0.7),
        .align = style_ == Style::kTable ? NumberPrint::Align::kCentre
                 : random_.chance(0.5)   ? NumberPrint::Align::kLeft
                                         : NumberPrint::Align::kRight,
    };
    // Word often leaves table letters close to the bottom rule.
    const double lowBaseline = style_ == Style::kTable && random_.chance(0.5) ? mm(random_.uniform(0.5, 1.2)) : 0;
    // Wide numbers in a narrow Word column break into one digit per line.
    const bool stacksDigits = style_ == Style::kTable && lowBaseline == 0 && random_.chance(0.3);
    const int rows = grid.blocks.front().rows;

    double x = grid.startX;
    double bottom = top;
    std::vector<scanner::Question> questions;
    int total = 0;
    for (const Block& block : grid.blocks) total += block.rows;
    const int last = total - random_.integer(1, 3);
    for (std::size_t i = 0; i < grid.blocks.size(); ++i) {
      const Block& block = grid.blocks[i];
      const double optionsLeft = x + grid.numberWidth;
      drawBlockFrame(grid, block, x, top);
      double y = top + grid.headerHeight;
      for (int row = 0; row < block.rows; ++row) {
        if (row > 0 && grid.rowsPerGroup > 0 && row % grid.rowsPerGroup == 0) y += grid.groupGap;
        const int number = grid.numberedAcross ? row * static_cast<int>(grid.blocks.size()) + static_cast<int>(i) + 1
                                               : static_cast<int>(i) * rows + row + 1;
        const double middle =
            lowBaseline > 0 ? y + block.rowPitch - lowBaseline - option_.size / 2 : y + block.rowPitch / 2;
        const bool isSpare = mix_ == Mix::kSpareRows && number > last;
        const int options = grid.optionCount - (mix_ == Mix::kFewerOptions && number > last ? 1 : 0);
        if (!isSpare) printNumber(numbers, number, x, grid.numberWidth, middle,
                    stacksDigits && block.rowPitch > page_.textSize * 2.2);
        scanner::Question question{.number = number, .options = {}};
        for (int option = 0; option < options; ++option) {
          const Point centre{optionsLeft + (option + 0.5) * block.optionPitch, middle};
          question.options.push_back(printOption(option_, centre, static_cast<char>('A' + option)));
        }
        if (!isSpare) questions.push_back(std::move(question));
        y += block.rowPitch;
      }
      bottom = std::max(bottom, y);
      x += grid.blockWidth(block) + grid.blockGap;
    }
    std::ranges::sort(questions, {}, &scanner::Question::number);
    for (const auto& question : questions) answer(question);
    layout_.questions = std::move(questions);
    return bottom;
  }

  // Five true or false questions that go on from the others, printed further apart.
  double drawSecondSection(const Grid& grid, double top) {
    double y = top + page_.textSize * 2;
    page_.writeBold({page_.left, y}, "Benar / Salah");
    const double optionPitch = grid.blocks.front().optionPitch * random_.uniform(1.3, 2.2);
    const double left = grid.startX;
    y += mm(9);
    if (style_ == Style::kEmptyBubbles) {
      for (int option = 0; option < 2; ++option) {
        const char letter = static_cast<char>('A' + option);
        page_.writeCentred(left + grid.numberWidth + (option + 0.5) * optionPitch, y - mm(4.5), {&letter, 1},
                           *page_.typeface.bold, page_.textSize);
      }
    }
    const NumberPrint numbers{page_.typeface.regular, true, NumberPrint::Align::kLeft};
    for (int row = 0; row < 5; ++row) {
      const int number = static_cast<int>(layout_.questions.size()) + 1;
      printNumber(numbers, number, left, grid.numberWidth, y, false);
      scanner::Question question{.number = number, .options = {}};
      for (int option = 0; option < 2; ++option) {
        const Point centre{left + grid.numberWidth + (option + 0.5) * optionPitch, y};
        question.options.push_back(printOption(option_, centre, static_cast<char>('A' + option)));
      }
      answer(question);
      layout_.questions.push_back(std::move(question));
      y += mm(8);
    }
    return y;
  }

  // The rules of a table and the letters above empty bubbles.
  void drawBlockFrame(const Grid& grid, const Block& block, double left, double top) {
    const double optionsLeft = left + grid.numberWidth;
    const double right = left + grid.blockWidth(block);
    if (style_ == Style::kEmptyBubbles) {
      for (int option = 0; option < grid.optionCount; ++option) {
        const char letter = static_cast<char>('A' + option);
        page_.writeCentred(optionsLeft + (option + 0.5) * block.optionPitch, top + mm(4.5), {&letter, 1},
                           *page_.typeface.bold, page_.textSize);
      }
    }
    if (style_ != Style::kTable) return;
    const double width = option_.lineWidth;
    const double firstRow = top + grid.headerHeight;
    const double bottom = top + grid.blockHeight(block);
    if (grid.headerHeight > 0) {
      const double baseline = top + (grid.headerHeight + page_.capHeight()) / 2;
      page_.writeCentred((left + optionsLeft) / 2, baseline, "No", *page_.typeface.bold, page_.textSize * 0.9);
      page_.writeCentred((optionsLeft + right) / 2, baseline, "Jawaban", *page_.typeface.bold, page_.textSize * 0.9);
      page_.canvas.strokeRect({left, top}, {right, firstRow}, width, page_.ink);
    }
    for (int row = 0; row <= block.rows; ++row) {
      const double y = firstRow + row * block.rowPitch;
      page_.canvas.fillRect({left - width / 2, y - width / 2}, {right + width / 2, y + width / 2}, page_.ink);
    }
    page_.canvas.fillRect({left - width / 2, firstRow}, {left + width / 2, bottom}, page_.ink);
    for (int option = 0; option <= grid.optionCount; ++option) {
      const double x = optionsLeft + option * block.optionPitch;
      page_.canvas.fillRect({x - width / 2, firstRow}, {x + width / 2, bottom}, page_.ink);
    }
  }

  struct NumberPrint {
    enum class Align { kLeft, kCentre, kRight };
    const Font* font;
    bool period;
    Align align;
  };

  void printNumber(const NumberPrint& print, int number, double left, double width, double middle, bool stacked) {
    const std::string digits = std::to_string(number);
    const double centre = left + width / 2;
    const double baseline = middle + page_.capHeight() / 2;
    if (stacked && digits.size() == 2) {
      const double offset = page_.textSize * 0.55;
      page_.writeCentred(centre, baseline - offset, digits.substr(0, 1), *print.font, page_.textSize);
      page_.writeCentred(centre, baseline + offset, digits.substr(1), *print.font, page_.textSize);
      return;
    }
    const std::string text = digits + (print.period ? "." : "");
    const double textWidth = print.font->textWidth(text, page_.textSize);
    const double x = print.align == NumberPrint::Align::kLeft     ? left
                     : print.align == NumberPrint::Align::kCentre ? centre - textWidth / 2
                                                                  : left + width - mm(2) - textWidth;
    page_.canvas.text(*print.font, page_.textSize, {x, baseline}, text, page_.ink);
  }

  void answer(const scanner::Question& question) {
    QuestionMarks& places = marks_.questions.emplace_back();
    if (!pen_ || penRandom_.chance(0.1)) return;
    const auto mark = [&](std::size_t option) {
      drawMark(page_.canvas, *pen_, mark_, centreOf(question.options[option]), option_.markSize(), penRandom_);
    };
    const auto last = static_cast<int>(question.options.size()) - 1;
    const auto choice = static_cast<std::size_t>(penRandom_.integer(0, last));
    mark(choice);
    places.marked.push_back(static_cast<int>(choice));
    if (penRandom_.chance(0.07)) {
      const auto other = (choice + 1) % question.options.size();
      mark(other);
      places.marked.push_back(static_cast<int>(other));
      // Half of the second marks are corrections, and the rest are double answers.
      if (penRandom_.chance(0.5)) {
        strikeOut(page_.canvas, *pen_, centreOf(question.options[choice]), option_.markSize(), penRandom_);
        places.struckOut.push_back(places.marked.front());
        places.marked.erase(places.marked.begin());
      }
    }
  }

  static Point centreOf(const Box& box) {
    return {(box.corners[0].x + box.corners[2].x) / 2, (box.corners[0].y + box.corners[2].y) / 2};
  }

  enum class Blanks { kDots, kLine, kTable };

  Style style_;
  Mix mix_;
  Version version_;
  // What is printed and what the student does are separate, so that two sheets can share a form.
  Random& random_;
  Random& penRandom_;
  PageWriter page_;
  OptionPrint option_;
  std::optional<Pen> pen_;
  Mark mark_{};
  Blanks blanks_;
  double fieldPitch_;
  int labelsUsed_ = 0;
  scanner::Layout layout_;
  SheetMarks marks_;
  std::map<std::string, std::string> tags_;
};

}

Page drawAnswerPage(Style style, Mix mix, bool filled, Version version, Random& print, Random& pen) {
  return AnswerPage{style, mix, filled, version, print, pen}.draw();
}

}
