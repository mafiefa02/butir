#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace butir::tools {

// A drawn character. `coverage` is how much ink each pixel gets, from 0 to 255.
struct Glyph {
  int left;
  int top;
  int width;
  int height;
  std::vector<std::uint8_t> coverage;
};

// Sizes are the height of the em square in pixels.
class Font {
 public:
  explicit Font(const std::string& path);
  ~Font();
  Font(const Font&) = delete;
  Font& operator=(const Font&) = delete;

  double capHeight(double size) const;
  double textWidth(std::string_view text, double size) const;
  // The middle of the ink, measured from where the character starts.
  double inkCentre(char character, double size) const;
  // Draws with the start of the baseline at (x, y).
  Glyph draw(char character, double size, double x, double y) const;

 private:
  struct Data;
  std::unique_ptr<Data> data_;
};

}
