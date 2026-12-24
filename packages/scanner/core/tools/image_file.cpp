#include "image_file.hpp"

#include "photo_file.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

#ifdef __APPLE__
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;
#endif

namespace butir::tools {

namespace {

std::string lowercaseExtension(const std::filesystem::path& path) {
  std::string extension = path.extension().string();
  std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return std::tolower(c); });
  return extension;
}

#ifdef __APPLE__
std::vector<std::uint8_t> convertHeic(const std::filesystem::path& path) {
  std::string folder = (std::filesystem::temp_directory_path() / "butir-XXXXXX").string();
  if (mkdtemp(folder.data()) == nullptr) throw std::runtime_error("Cannot make a temporary folder");
  const std::string source = std::filesystem::absolute(path).string();
  const std::string target = folder + "/photo.jpg";
  const char* arguments[]{"/usr/bin/sips", "-s",          "format",      "jpeg",
                          "-s",            "formatOptions", "95",         source.c_str(),
                          "--out",         target.c_str(), nullptr};

  posix_spawn_file_actions_t silence;
  posix_spawn_file_actions_init(&silence);
  posix_spawn_file_actions_addopen(&silence, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
  posix_spawn_file_actions_addopen(&silence, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
  pid_t child = 0;
  int status = 1;
  const bool started = posix_spawn(&child, arguments[0], &silence, nullptr,
                                   const_cast<char* const*>(arguments), environ) == 0;
  posix_spawn_file_actions_destroy(&silence);
  const bool converted = started && waitpid(child, &status, 0) == child && status == 0 &&
                         std::filesystem::exists(target);
  std::vector<std::uint8_t> bytes;
  if (converted) bytes = bridge::readFile(target);
  std::filesystem::remove_all(folder);
  if (!converted) throw std::runtime_error("The HEIC photo " + path.string() + " could not be converted");
  return bytes;
}
#endif

}

ColorImage decodeImage(const std::vector<std::uint8_t>& bytes) {
  bridge::Pixels decoded = bridge::decodePhoto(bytes);
  return {decoded.width, decoded.height, std::move(decoded.values)};
}

ColorImage readImage(const std::filesystem::path& path) {
  std::vector<std::uint8_t> bytes = bridge::readFile(path);
  if (const std::string extension = lowercaseExtension(path); extension == ".heic" || extension == ".heif") {
#ifdef __APPLE__
    bytes = convertHeic(path);
#else
    throw std::runtime_error("HEIC photos can only be read on a Mac. Convert " + path.string() + " to JPEG first");
#endif
  }
  try {
    return decodeImage(bytes);
  } catch (const std::runtime_error& error) {
    throw std::runtime_error("The file " + path.string() + " is " + error.what());
  }
}

void writeJpeg(const std::filesystem::path& path, const ColorImage& image, int quality) {
  const std::vector<std::uint8_t> bytes = encodeJpeg(image, quality);
  std::ofstream output{path, std::ios::binary};
  output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (!output.flush()) throw std::runtime_error("Cannot write " + path.string());
}

}
