#include "arguments.hpp"
#include "image_file.hpp"
#include "sheet.hpp"

#include <array>
#include <filesystem>

using namespace butir::tools;

int main(int count, char** words) {
  return runProgram([&] {
    constexpr std::array<std::string_view, 2> kOptions{"--condition", "--seed"};
    const Arguments arguments{count, words, kOptions};
    std::string names;
    for (const Condition condition : kConditions) names += " " + std::string{nameOf(condition)};
    const std::string* name = arguments.option("--condition");
    if (arguments.values().size() != 2 || name == nullptr) {
      throw std::runtime_error("Use: photograph <image> <out.jpg> --condition <name> [--seed S]\nConditions:" + names);
    }
    const std::optional<Condition> condition = conditionNamed(*name);
    if (!condition) throw std::runtime_error("Unknown condition " + *name + ". Use one of:" + names);
    const std::filesystem::path source = arguments.values()[0];
    const std::filesystem::path target = arguments.values()[1];
    if (std::filesystem::weakly_canonical(source) == std::filesystem::weakly_canonical(target)) {
      throw std::runtime_error("The photo would overwrite the image");
    }

    Random random{arguments.number("--seed", 1)};
    const Photo photo = takePhoto(readImage(source), *condition, {}, random);
    writeJpeg(target, photo.image, photo.jpegQuality);
    return 0;
  });
}
