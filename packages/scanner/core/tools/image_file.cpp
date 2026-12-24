#include "image_file.hpp"

#include "stb.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>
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

// The EXIF orientation of a JPEG, from 1 to 8. 1 is upright, and also the answer for a
// file without one.
int orientationOf(const std::vector<std::uint8_t>& bytes) {
  constexpr std::uint16_t kOrientationTag = 0x0112;
  if (bytes.size() < 4 || bytes[0] != 0xFF || bytes[1] != 0xD8) return 1;

  std::size_t segment = 2;
  while (segment + 4 <= bytes.size() && bytes[segment] == 0xFF && bytes[segment + 1] != 0xDA) {
    const std::size_t length = bytes[segment + 2] * 256u + bytes[segment + 3];
    const std::size_t end = segment + 2 + length;
    const std::size_t tiff = segment + 10;
    if (length < 2 || end > bytes.size()) return 1;
    if (bytes[segment + 1] == 0xE1 && tiff + 8 <= end &&
        std::memcmp(&bytes[segment + 4], "Exif\0\0", 6) == 0) {
      const bool littleEndian = bytes[tiff] == 'I';
      const auto read = [&](std::size_t offset, int size) -> std::optional<std::uint32_t> {
        if (offset > end - tiff || static_cast<std::size_t>(size) > end - tiff - offset) return {};
        std::uint32_t value = 0;
        for (int i = 0; i < size; ++i) {
          const std::size_t index = tiff + offset + static_cast<std::size_t>(littleEndian ? size - 1 - i : i);
          value = value << 8 | bytes[index];
        }
        return value;
      };
      const std::size_t directory = read(4, 4).value_or(0);
      const std::uint32_t count = read(directory, 2).value_or(0);
      for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t entry = directory + 2 + 12 * std::size_t{i};
        if (read(entry, 2) != kOrientationTag) continue;
        const std::uint32_t value = read(entry + 8, 2).value_or(1);
        return value >= 1 && value <= 8 ? static_cast<int>(value) : 1;
      }
      return 1;
    }
    segment = end;
  }
  return 1;
}

ColorImage turnUpright(ColorImage stored, int orientation) {
  if (orientation == 1) return stored;
  const bool swapsSides = orientation >= 5;
  ColorImage upright{swapsSides ? stored.height : stored.width,
                     swapsSides ? stored.width : stored.height, Color{0, 0, 0}};
  const int right = stored.width - 1;
  const int bottom = stored.height - 1;
  for (int y = 0; y < upright.height; ++y) {
    for (int x = 0; x < upright.width; ++x) {
      const auto [fromX, fromY] = [&]() -> std::pair<int, int> {
        switch (orientation) {
          case 2: return {right - x, y};
          case 3: return {right - x, bottom - y};
          case 4: return {x, bottom - y};
          case 5: return {y, x};
          case 6: return {y, bottom - x};
          case 7: return {right - y, bottom - x};
          default: return {right - y, x};
        }
      }();
      std::copy_n(stored.at(fromX, fromY), 3, upright.at(x, y));
    }
  }
  return upright;
}

std::vector<std::uint8_t> readBytes(const std::filesystem::path& path) {
  if (!std::filesystem::exists(path)) throw std::runtime_error("The file " + path.string() + " does not exist");
  std::ifstream input{path, std::ios::binary};
  if (!input || std::filesystem::is_directory(path)) {
    throw std::runtime_error("The file " + path.string() + " cannot be opened");
  }
  return {std::istreambuf_iterator<char>{input}, {}};
}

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
  if (converted) bytes = readBytes(target);
  std::filesystem::remove_all(folder);
  if (!converted) throw std::runtime_error("The HEIC photo " + path.string() + " could not be converted");
  return bytes;
}
#endif

}

ColorImage decodeImage(const std::vector<std::uint8_t>& bytes) {
  return turnUpright(decodeStoredPixels(bytes), orientationOf(bytes));
}

ColorImage readImage(const std::filesystem::path& path) {
  std::vector<std::uint8_t> bytes = readBytes(path);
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
