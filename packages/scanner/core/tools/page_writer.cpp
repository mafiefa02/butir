#include "page_writer.hpp"

#include <array>
#include <cctype>
#include <string>

namespace butir::tools {

namespace {

using namespace std::string_view_literals;

constexpr std::array kWords{
    "ibu"sv,      "pergi"sv,   "ke"sv,       "pasar"sv,   "membeli"sv, "sayur"sv,  "dan"sv,
    "buah"sv,     "pada"sv,    "pagi"sv,     "hari"sv,    "seorang"sv, "petani"sv, "menanam"sv,
    "padi"sv,     "di"sv,      "sawah"sv,    "yang"sv,    "luas"sv,    "air"sv,    "mengalir"sv,
    "dari"sv,     "tempat"sv,  "tinggi"sv,   "rendah"sv,  "tentukan"sv, "nilai"sv, "berikut"sv,
    "gambar"sv,   "tersebut"sv, "merupakan"sv, "contoh"sv, "hewan"sv,  "tumbuhan"sv, "besar"sv,
    "energi"sv,   "cahaya"sv,  "matahari"sv, "digunakan"sv, "untuk"sv, "proses"sv, "sebuah"sv,
    "kereta"sv,   "bergerak"sv, "dengan"sv,  "kecepatan"sv, "tetap"sv, "perhatikan"sv, "kalimat"sv,
};
constexpr std::array kFirstNames{"Sekar"sv, "Bagas"sv,  "Tirta"sv, "Laras"sv, "Wulan"sv,
                                 "Jaka"sv,  "Melati"sv, "Rimba"sv, "Kenanga"sv, "Surya"sv};
constexpr std::array kLastNames{"Contoh"sv, "Rekaan"sv, "Misalnya"sv, "Uji Coba"sv, "Samudra"sv, "Angkasa"sv};
constexpr std::array kSchools{"SMP NUSA REKAAN 1"sv, "SD CONTOH CERIA 03"sv, "SMA BINTANG KHAYAL"sv,
                              "MTs TAMAN ANGAN"sv, "SMK KARYA MISALNYA 2"sv};
constexpr std::array kTowns{"Kota Contoh"sv, "Kabupaten Rekaan"sv, "Kecamatan Misalnya"sv};
constexpr std::array kExams{"PENILAIAN AKHIR SEMESTER"sv, "PENILAIAN TENGAH SEMESTER GANJIL"sv,
                            "ULANGAN HARIAN"sv, "SUMATIF AKHIR TAHUN"sv};
constexpr std::array kMonths{"Januari"sv, "Maret"sv, "Mei"sv, "Juni"sv, "September"sv, "Desember"sv};

}

std::string makeSentence(Random& random, int words) {
  std::string sentence;
  for (int i = 0; i < words; ++i) {
    if (i > 0) sentence += ' ';
    sentence += random.pick(kWords);
  }
  sentence[0] = static_cast<char>(std::toupper(sentence[0]));
  return sentence;
}

std::string makeName(Random& random) {
  std::string name{random.pick(kFirstNames)};
  name += ' ';
  name += random.pick(kLastNames);
  return name;
}

std::string makeDate(Random& random) {
  std::string date = std::to_string(random.integer(1, 28)) + " ";
  date += random.pick(kMonths);
  return date + " 2031";
}

PageWriter::PageWriter(Random& random)
    : random{random},
      // F4 or A4.
      image{random.chance(0.5) ? ColorImage{1693, 2598, Color{250, 250, 248}}
                               : ColorImage{1654, 2339, Color{250, 250, 248}}},
      canvas{image} {
  if (random.chance(0.06)) {
    // Cheap recycled paper is a gray brown.
    image = ColorImage{image.width, image.height, Color{216, 207, 192}};
  }
  const auto level = static_cast<std::uint8_t>(random.integer(10, 60));
  ink = {.color = {level, level, level}};
  const double face = random.uniform(0, 1);
  const Fonts& all = fonts();
  if (face < 0.6) {
    typeface = {&all.serif, &all.serifBold};
  } else if (face < 0.85) {
    typeface = {&all.sans, &all.sansBold};
  } else {
    typeface = {&all.carlito, &all.carlito};
  }
  textSize = points(random.uniform(10, 12.5));
  left = mm(random.uniform(12, 20));
  right = width() - mm(random.uniform(12, 20));
}

void PageWriter::write(Point baseline, std::string_view text) {
  canvas.text(*typeface.regular, textSize, baseline, text, ink);
}

void PageWriter::writeBold(Point baseline, std::string_view text) {
  canvas.text(*typeface.bold, textSize, baseline, text, ink);
}

void PageWriter::writeCentred(double centreX, double baseline, std::string_view text, const Font& font,
                              double size) {
  canvas.text(font, size, {centreX - font.textWidth(text, size) / 2, baseline}, text, ink);
}

double PageWriter::writeParagraph(double from, double to, double baseline, int lines) {
  for (int i = 0; i < lines; ++i) {
    // The last line ends early, as in a normal paragraph.
    const double limit = i + 1 < lines ? to - from : (to - from) * random.uniform(0.3, 0.9);
    std::string line = makeSentence(random, 2);
    while (true) {
      std::string longer = line + ' ';
      longer += random.pick(kWords);
      if (textWidth(longer) > limit) break;
      line = longer;
    }
    write({from, baseline}, line);
    baseline += textSize * 1.25;
  }
  return baseline;
}

void PageWriter::drawLeader(Leader leader, double from, double to, double baseline) {
  if (leader == Leader::kLine) {
    canvas.fillRect({from, baseline - mm(0.15)}, {to, baseline + mm(0.15)}, ink);
    return;
  }
  const double pitch = textWidth(".") * (random.chance(0.5) ? 1 : 1.35);
  for (double x = from; x + pitch <= to; x += pitch) write({x, baseline}, ".");
}

double PageWriter::writeHeading(double top, std::string_view title) {
  const double centre = width() / 2;
  double y = top;
  if (random.chance(0.6)) {
    const double large = textSize * random.uniform(1.15, 1.45);
    if (random.chance(0.6)) {
      y += large;
      writeCentred(centre, y, "YAYASAN PENDIDIKAN CONTOH", *typeface.bold, textSize);
    }
    y += large * 1.1;
    writeCentred(centre, y, random.pick(kSchools), *typeface.bold, large);
    y += textSize * 1.2;
    std::string address = "Jalan Rekaan No. " + std::to_string(random.integer(1, 99)) + ", ";
    address += random.pick(kTowns);
    writeCentred(centre, y, address, *typeface.regular, textSize * 0.85);
    y += mm(random.uniform(2, 4));
    canvas.fillRect({left, y}, {right, y + mm(0.9)}, ink);
    if (random.chance(0.5)) canvas.fillRect({left, y + mm(1.4)}, {right, y + mm(1.7)}, ink);
    y += mm(3);
  }
  y += textSize * 1.3;
  const double titleSize = textSize * random.uniform(1.05, 1.3);
  writeCentred(centre, y, title, *typeface.bold, titleSize);
  if (random.chance(0.35)) {
    const double half = typeface.bold->textWidth(title, titleSize) / 2;
    canvas.fillRect({centre - half, y + mm(0.6)}, {centre + half, y + mm(0.9)}, ink);
  }
  if (random.chance(0.6)) {
    y += titleSize * 1.25;
    writeCentred(centre, y, random.pick(kExams), *typeface.bold, textSize);
  }
  return y + mm(random.uniform(2, 5));
}

void PageWriter::writeEssay(double top, double bottom) {
  const Leader leader = random.chance(0.7) ? Leader::kDots : Leader::kLine;
  const double pitch = mm(random.uniform(7, 10));
  const int linesPerQuestion = random.integer(1, 4);
  const double indent = left + textWidth("10. ") + mm(1);
  int line = 0;
  for (double y = top + pitch; y <= bottom; y += pitch, ++line) {
    if (line % linesPerQuestion == 0) write({left, y}, std::to_string(line / linesPerQuestion + 1) + ".");
    drawLeader(leader, indent, right, y);
  }
}

}
