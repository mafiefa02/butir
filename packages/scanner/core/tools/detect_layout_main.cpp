#include "arguments.hpp"
#include "draw_layout.hpp"
#include "image_file.hpp"
#include "layout_file.hpp"

#include <array>
#include <filesystem>

using namespace butir::tools;

namespace {

LayoutFile toFile(const ColorImage& photo, const Banner& banner, butir::scanner::Layout layout) {
  LayoutFile file{.imageWidth = photo.width, .imageHeight = photo.height, .tags = {}, .layout = std::nullopt, .marks = {}};
  file.tags[std::string{kScannerTag}] = banner.verdict == Verdict::kFound    ? "found"
                        : banner.verdict == Verdict::kUnsure ? "unsure"
                                                             : "not-found";
  if (!layout.questions.empty()) file.layout = std::move(layout);
  return file;
}

}

int main(int count, char** words) {
  return runProgram([&] {
    constexpr std::array<std::string_view, 1> kOptions{"--out"};
    const Arguments arguments{count, words, kOptions};
    if (arguments.values().size() != 1) throw std::runtime_error("Use: detect_layout <photo> [--out <picture>]");
    const std::filesystem::path source = arguments.values()[0];
    const std::string* out = arguments.option("--out");
    std::filesystem::path picture = source;
    picture.replace_extension(".layout.jpg");
    if (out != nullptr) picture = *out;
    if (std::filesystem::weakly_canonical(source) == std::filesystem::weakly_canonical(picture)) {
      throw std::runtime_error("The picture would overwrite the photo");
    }

    const ColorImage photo = readImage(source);
    const GrayImage gray = toGray(photo);
    const butir::scanner::LayoutDetection detection = butir::scanner::detectLayout(gray.view());
    const Banner banner = describeDetection(detection);
    const butir::scanner::Layout layout = layoutOf(detection);
    writeJpeg(picture, drawLayout(photo, layout, banner), 90);

    // The existing file may hold corrections that a person made by hand.
    std::filesystem::path text = source;
    text.replace_extension(".layout.txt");
    const bool keepsOldText = std::filesystem::exists(text);
    const std::filesystem::path oldText = text;
    if (keepsOldText) text.replace_filename(source.stem().string() + ".detected.txt");
    writeLayoutFile(text, toFile(photo, banner, layout));

    for (const std::string& line : banner.lines) std::cout << line << '\n';
    std::cout << "Picture: " << picture.string() << "\nLayout file: " << text.string() << '\n';
    if (keepsOldText) std::cout << "Kept " << oldText.string() << " as it was\n";
    return 0;
  });
}
