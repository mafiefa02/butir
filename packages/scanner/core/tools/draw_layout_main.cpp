#include "arguments.hpp"
#include "draw_layout.hpp"
#include "image_file.hpp"
#include "layout_file.hpp"

#include <filesystem>

using namespace butir::tools;

// Draws a layout file on its photo, to check a file that was corrected by hand.
int main(int count, char** words) {
  return runProgram([&] {
    const Arguments arguments{count, words, {}};
    if (arguments.values().size() != 3) throw std::runtime_error("Use: draw_layout <photo> <layout.txt> <out.jpg>");
    const std::filesystem::path source = arguments.values()[0];
    const std::filesystem::path target = arguments.values()[2];
    if (std::filesystem::weakly_canonical(source) == std::filesystem::weakly_canonical(target)) {
      throw std::runtime_error("The picture would overwrite the photo");
    }
    const LayoutFile file = readLayoutFile(std::filesystem::path{arguments.values()[1]});
    std::string line = file.layout ? "LAYOUT FILE:" : "LAYOUT FILE: not an answer sheet";
    for (const auto& [name, value] : file.tags) line += " " + name + "=" + value;
    const Banner banner{file.layout ? Verdict::kFound : Verdict::kNotFound, {line}};
    writeJpeg(target, drawLayout(readImage(source), file.layout.value_or(butir::scanner::Layout{}), banner), 90);
    return 0;
  });
}
