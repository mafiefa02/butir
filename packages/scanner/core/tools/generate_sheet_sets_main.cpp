#include "arguments.hpp"
#include "image_file.hpp"
#include "parallel.hpp"
#include "sheet.hpp"

#include <array>
#include <cstdio>
#include <filesystem>

using namespace butir::tools;

// Makes the photos that score_readings reads, in one folder for each form.
int main(int count, char** words) {
  return runProgram([&] {
    constexpr std::array<std::string_view, 2> kOptions{"--forms", "--seed"};
    const Arguments arguments{count, words, kOptions};
    if (arguments.values().size() != 1) {
      throw std::runtime_error("Use: generate_sheet_sets <folder> [--forms N] [--seed S]");
    }
    const std::filesystem::path folder = arguments.values()[0];
    const std::uint64_t forms = arguments.number("--forms", 15);
    const std::uint64_t seed = arguments.number("--seed", 601);
    if (forms < 1 || forms > 999) throw std::runtime_error("--forms must be from 1 to 999");

    const auto folderOf = [&](int form) {
      char name[32];
      std::snprintf(name, sizeof name, "seed-%llu-form-%03d", static_cast<unsigned long long>(seed), form + 1);
      return folder / name;
    };
    for (int form = 0; form < static_cast<int>(forms); ++form) std::filesystem::create_directories(folderOf(form));
    constexpr int kPhotos = static_cast<int>(kSetPhotos.size());
    runInParallel(static_cast<int>(forms) * kPhotos, [&](int i) {
      const int form = i / kPhotos;
      const SetPhoto photo = kSetPhotos[static_cast<std::size_t>(i % kPhotos)];
      const Sheet sheet = makeSetPhoto(seed, form, photo);
      const std::string name{nameOf(photo)};
      writeJpeg(folderOf(form) / (name + ".jpg"), sheet.photo, sheet.jpegQuality);
      writeLayoutFile(folderOf(form) / (name + ".layout.txt"), sheet.truth);
    });
    std::cout << "Made " << forms << " forms with " << kPhotos << " photos each in " << folder.string() << '\n';
    return 0;
  });
}
