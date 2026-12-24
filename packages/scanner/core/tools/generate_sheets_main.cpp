#include "arguments.hpp"
#include "image_file.hpp"
#include "parallel.hpp"
#include "sheet.hpp"

#include <array>
#include <cstdio>
#include <filesystem>

using namespace butir::tools;

int main(int count, char** words) {
  return runProgram([&] {
    constexpr std::array<std::string_view, 2> kOptions{"--count", "--seed"};
    const Arguments arguments{count, words, kOptions};
    if (arguments.values().size() != 1) {
      throw std::runtime_error("Use: generate_sheets <folder> [--count N] [--seed S]");
    }
    const std::filesystem::path folder = arguments.values()[0];
    const std::uint64_t sheets = arguments.number("--count", 99);
    const std::uint64_t seed = arguments.number("--seed", 1);
    if (sheets < 1 || sheets > 9999) throw std::runtime_error("--count must be from 1 to 9999");

    std::filesystem::create_directories(folder);
    runInParallel(static_cast<int>(sheets), [&](int index) {
      const Sheet sheet = makeSheet(seed, index);
      char name[32];
      std::snprintf(name, sizeof name, "sheet-%04d", index + 1);
      writeJpeg(folder / (std::string{name} + ".jpg"), sheet.photo, sheet.jpegQuality);
      writeLayoutFile(folder / (std::string{name} + ".layout.txt"), sheet.truth);
    });
    std::cout << "Made " << sheets << " sheets in " << folder.string() << '\n';
    return 0;
  });
}
