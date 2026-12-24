#include "layout_file.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace butir::tools {

namespace {

using scanner::Box;
using scanner::Layout;

void writeBox(std::ostream& output, const char* word, const Box& box) {
  output << word;
  for (const auto& corner : box.corners) {
    char text[64];
    std::snprintf(text, sizeof text, " %.2f %.2f", corner.x, corner.y);
    output << text;
  }
  output << '\n';
}

class Reader {
 public:
  explicit Reader(std::istream& input) : input_{input} {}

  LayoutFile read() {
    if (!nextLine() || word_ != "butir-layout" || number() != 1) fail("expected \"butir-layout 1\"");
    endOfLine();
    if (!nextLine() || word_ != "image") fail("expected \"image <width> <height>\"");
    LayoutFile file{.imageWidth = number(), .imageHeight = number(), .tags = {}, .layout = {}, .marks = {}};
    if (file.imageWidth < 1 || file.imageHeight < 1) fail("the image size must be 1 or more");
    endOfLine();

    Layout layout;
    bool hasNoLayout = false;
    while (nextLine()) {
      if (word_ == "tag") {
        readTag(file);
        continue;
      }
      if (word_ == "marked" || word_ == "struck-out") {
        if (file.marks.questions.empty()) fail("\"" + word_ + "\" needs a question above it");
        QuestionMarks& marks = file.marks.questions.back();
        (word_ == "marked" ? marks.marked : marks.struckOut).push_back(number());
      } else if (word_ == "marked-digit") {
        readMarkedDigit(file.marks);
      } else if (word_ == "no-layout") {
        hasNoLayout = true;
      } else if (word_ == "question") {
        requireOptions(layout);
        layout.questions.push_back({.number = number(), .options = {}});
        file.marks.questions.emplace_back();
      } else if (word_ == "option") {
        if (layout.questions.empty()) fail("an option needs a question above it");
        layout.questions.back().options.push_back(box());
      } else if (word_ == "writing-field") {
        layout.writingFields.push_back({box()});
      } else if (word_ == "number-grid") {
        readNumberGrid(layout, file.marks);
      } else {
        fail("unknown word \"" + word_ + "\"");
      }
      endOfLine();
    }
    requireOptions(layout);
    if (hasNoLayout && !(layout.questions.empty() && layout.writingFields.empty() && layout.numberGrids.empty())) {
      fail("a file with \"no-layout\" cannot also have a layout");
    }
    if (!hasNoLayout) {
      if (layout.questions.empty()) fail("expected a question or \"no-layout\"");
      file.layout = std::move(layout);
    }
    return file;
  }

 private:
  [[noreturn]] void fail(const std::string& message) const {
    throw std::runtime_error("line " + std::to_string(lineNumber_) + ": " + message);
  }

  bool nextLine() {
    std::string text;
    while (std::getline(input_, text)) {
      ++lineNumber_;
      line_ = std::istringstream{text};
      word_.clear();
      if (line_ >> word_ && word_.front() != '#') return true;
    }
    word_.clear();
    return false;
  }

  int number() {
    int value = 0;
    if (!(line_ >> value)) fail("expected a whole number after \"" + word_ + "\"");
    return value;
  }

  Box box() {
    Box box{};
    for (auto& corner : box.corners) {
      if (!(line_ >> corner.x >> corner.y)) fail("expected 8 numbers after \"" + word_ + "\"");
    }
    return box;
  }

  void endOfLine() {
    std::string rest;
    if (line_ >> rest) fail("unexpected \"" + rest + "\"");
  }

  void readTag(LayoutFile& file) {
    std::string tag;
    std::getline(line_ >> std::ws, tag);
    const std::size_t equals = tag.find('=');
    if (equals == std::string::npos || equals == 0) fail("expected \"tag name=value\"");
    file.tags[tag.substr(0, equals)] = tag.substr(equals + 1);
  }

  void readMarkedDigit(SheetMarks& marks) {
    if (marks.numberGrids.empty()) fail("a marked-digit needs a number-grid above it");
    const auto column = static_cast<std::size_t>(number());
    if (column >= marks.numberGrids.back().size()) fail("the number-grid has no such column");
    marks.numberGrids.back()[column].push_back(number());
  }

  void readNumberGrid(Layout& layout, SheetMarks& marks) {
    const int columns = number();
    if (columns < 1 || columns > 100) fail("a number-grid needs 1 to 100 columns");
    endOfLine();
    scanner::NumberGrid grid{.columns = std::vector<std::array<Box, 10>>(static_cast<std::size_t>(columns))};
    for (auto& column : grid.columns) {
      for (Box& digit : column) {
        if (!nextLine() || word_ != "digit") fail("a number-grid needs 10 \"digit\" lines for each column");
        digit = box();
        endOfLine();
      }
    }
    layout.numberGrids.push_back(std::move(grid));
    marks.numberGrids.emplace_back(static_cast<std::size_t>(columns));
  }

  void requireOptions(const Layout& layout) const {
    if (!layout.questions.empty() && layout.questions.back().options.empty()) {
      fail("question " + std::to_string(layout.questions.back().number) + " has no options");
    }
  }

  std::istream& input_;
  std::istringstream line_;
  std::string word_;
  int lineNumber_ = 0;
};

}

void writeLayoutFile(std::ostream& output, const LayoutFile& file) {
  output << "butir-layout 1\nimage " << file.imageWidth << ' ' << file.imageHeight << '\n';
  for (const auto& [name, value] : file.tags) output << "tag " << name << '=' << value << '\n';
  if (!file.layout) {
    output << "no-layout\n";
    return;
  }
  for (std::size_t i = 0; i < file.layout->questions.size(); ++i) {
    const auto& question = file.layout->questions[i];
    output << "question " << question.number << '\n';
    for (const Box& option : question.options) writeBox(output, "option", option);
    if (i >= file.marks.questions.size()) continue;
    for (const int option : file.marks.questions[i].marked) output << "marked " << option << '\n';
    for (const int option : file.marks.questions[i].struckOut) output << "struck-out " << option << '\n';
  }
  for (const auto& field : file.layout->writingFields) writeBox(output, "writing-field", field.area);
  for (std::size_t i = 0; i < file.layout->numberGrids.size(); ++i) {
    const auto& grid = file.layout->numberGrids[i];
    output << "number-grid " << grid.columns.size() << '\n';
    for (const auto& column : grid.columns) {
      for (const Box& digit : column) writeBox(output, "digit", digit);
    }
    if (i >= file.marks.numberGrids.size()) continue;
    for (std::size_t column = 0; column < file.marks.numberGrids[i].size(); ++column) {
      for (const int digit : file.marks.numberGrids[i][column]) {
        output << "marked-digit " << column << ' ' << digit << '\n';
      }
    }
  }
}

void writeLayoutFile(const std::filesystem::path& path, const LayoutFile& file) {
  std::ofstream output{path};
  writeLayoutFile(output, file);
  if (!output.flush()) throw std::runtime_error("Cannot write " + path.string());
}

LayoutFile readLayoutFile(std::istream& input) { return Reader{input}.read(); }

LayoutFile readLayoutFile(const std::filesystem::path& path) {
  std::ifstream input{path};
  if (!input) throw std::runtime_error("The file " + path.string() + " cannot be opened");
  try {
    return readLayoutFile(input);
  } catch (const std::runtime_error& error) {
    throw std::runtime_error(path.string() + ", " + error.what());
  }
}

}
