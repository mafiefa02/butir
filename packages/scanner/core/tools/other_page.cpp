#include "marks.hpp"
#include "page.hpp"
#include "page_writer.hpp"

#include <algorithm>
#include <vector>

namespace butir::tools {

namespace {

using namespace std::string_view_literals;

// Questions with their answer texts, such as "A. pagi hari".
void drawQuestionPaper(PageWriter& page) {
  Random& random = page.random;
  double top = page.writeHeading(mm(12), "SOAL PILIHAN GANDA");
  const int columns = random.integer(1, 2);
  const bool optionsInOneLine = random.chance(0.4);
  const double columnWidth = (page.right - page.left - (columns - 1) * mm(8)) / columns;
  const double bottom = page.height() - mm(15);
  const double line = page.textSize * 1.25;
  int number = 1;
  for (int column = 0; column < columns; ++column) {
    const double left = page.left + column * (columnWidth + mm(8));
    const double textLeft = left + page.textWidth("00. ");
    double y = top + line;
    while (y + 6 * line < bottom) {
      page.write({left, y}, std::to_string(number++) + ".");
      y = page.writeParagraph(textLeft, left + columnWidth, y, random.integer(1, 2));
      for (int option = 0; option < 4; ++option) {
        std::string text(1, static_cast<char>('A' + option));
        text += ". ";
        if (optionsInOneLine) {
          text += std::to_string(random.integer(2, 99));
          page.write({textLeft + option * (left + columnWidth - textLeft) / 4, y}, text);
        } else {
          text += makeSentence(random, random.integer(1, 3));
          page.write({textLeft, y}, text);
          y += line;
        }
      }
      y += optionsInOneLine ? line * 1.6 : line * 0.4;
    }
  }
}

void drawPlainText(PageWriter& page) {
  double y = page.writeHeading(mm(12), "PENGUMUMAN") + page.textSize;
  while (y < page.height() - mm(60)) {
    const int lines = page.random.integer(3, 8);
    y = page.writeParagraph(page.left, page.right, y, lines) + page.textSize * 0.8;
  }
}

void drawEssaySheet(PageWriter& page) {
  const double y = page.writeHeading(mm(12), "LEMBAR JAWABAN URAIAN") + page.textSize;
  page.write({page.left, y}, "Nama :");
  page.drawLeader(Leader::kDots, page.left + mm(25), page.left + mm(95), y);
  page.writeEssay(y + mm(6), page.height() - mm(15));
}

// A ruled table. The first cell of each row is `firstCell(row)`, the others `cell(row)`.
template <typename First, typename Cell>
void drawTable(PageWriter& page, double top, std::vector<double> widths, int rows, double rowHeight,
               First firstCell, Cell cell) {
  double total = 0;
  for (const double width : widths) total += width;
  for (double& width : widths) width *= (page.right - page.left) / total;
  for (int row = 0; row < rows; ++row) {
    double x = page.left;
    const double y = top + row * rowHeight;
    for (std::size_t column = 0; column < widths.size(); ++column) {
      page.canvas.strokeRect({x, y}, {x + widths[column], y + rowHeight}, mm(0.25), page.ink);
      const std::string text = column == 0 ? firstCell(row) : cell(row, column);
      page.write({x + mm(1.5), y + (rowHeight + page.capHeight()) / 2}, text);
      x += widths[column];
    }
  }
}

void drawTimetable(PageWriter& page) {
  constexpr std::array kDays{"Senin"sv, "Selasa"sv, "Rabu"sv, "Kamis"sv, "Jumat"sv};
  constexpr std::array kSubjects{"MTK"sv, "IPA"sv, "IPS"sv, "PKn"sv, "B. Ind"sv, "Seni"sv, "PJOK"sv};
  const double top = page.writeHeading(mm(12), "JADWAL PELAJARAN") + mm(4);
  const double rowHeight = mm(page.random.uniform(9, 14));
  drawTable(
      page, top, {1.2, 1, 1, 1, 1, 1}, page.random.integer(8, 12), rowHeight,
      [](int row) { return row == 0 ? "Jam" : std::to_string(6 + row) + ".00"; },
      [&](int row, std::size_t column) {
        return std::string{row == 0 ? kDays[column - 1] : page.random.pick(kSubjects)};
      });
}

void drawGradeTable(PageWriter& page) {
  const double top = page.writeHeading(mm(12), "DAFTAR NILAI SISWA") + mm(4);
  const double rowHeight = mm(page.random.uniform(6.5, 8));
  const int rows = std::min(36, static_cast<int>((page.height() - mm(15) - top) / rowHeight));
  drawTable(
      page, top, {0.7, 4, 1, 1, 1, 1}, rows, rowHeight,
      [](int row) { return row == 0 ? "No" : std::to_string(row); },
      [&](int row, std::size_t column) -> std::string {
        if (column == 1) return row == 0 ? "Nama Siswa" : makeName(page.random);
        return row == 0 ? "T" + std::to_string(column - 1) : std::to_string(page.random.integer(55, 100));
      });
}

// A wooden desk with a pen on it and no paper.
void drawDesk(PageWriter& page) {
  const std::uint64_t seed = page.random.bits();
  for (int y = 0; y < page.image.height; ++y) {
    for (int x = 0; x < page.image.width; ++x) {
      const double shade = 0.75 + 0.35 * smoothNoise(seed, x / 260.0, y / 9.0) + 0.1 * noiseAt(seed, x, y);
      std::uint8_t* pixel = page.image.at(x, y);
      pixel[0] = static_cast<std::uint8_t>(160 * shade);
      pixel[1] = static_cast<std::uint8_t>(118 * shade);
      pixel[2] = static_cast<std::uint8_t>(78 * shade);
    }
  }
  const Point from{page.width() * page.random.uniform(0.2, 0.4), page.height() * page.random.uniform(0.3, 0.7)};
  const Point to{from.x + mm(100), from.y + mm(page.random.uniform(-60, 60))};
  page.canvas.line(from, to, mm(8), {.color = {30, 50, 120}});
}

}

Page drawOtherPage(OtherPage kind, Random& random) {
  PageWriter page{random};
  const auto finish = [&](const char* name) -> Page {
    return {std::move(page.image), {{"kind", name}}, std::nullopt, {}};
  };
  switch (kind) {
    case OtherPage::kQuestionPaper: drawQuestionPaper(page); return finish("question-paper");
    case OtherPage::kPlainText: drawPlainText(page); return finish("plain-text");
    case OtherPage::kEssay: drawEssaySheet(page); return finish("essay");
    case OtherPage::kTimetable: drawTimetable(page); return finish("timetable");
    case OtherPage::kGradeTable: drawGradeTable(page); return finish("grade-table");
    case OtherPage::kDesk: break;
  }
  drawDesk(page);
  return finish("desk");
}

}
