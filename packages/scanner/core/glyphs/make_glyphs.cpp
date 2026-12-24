// Run: cmake -S core/glyphs -B /tmp/glyphs && cmake --build /tmp/glyphs && /tmp/glyphs/make_glyphs > core/src/glyph_table.hpp
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr int kGridSize = 16;
constexpr int kCellPixels = 16;
constexpr std::string_view kCharacters = "ABCDEF0123456789";
constexpr const char* kFonts[] = {"DejaVuSans", "DejaVuSans-Bold", "DejaVuSerif",
                                  "DejaVuSerif-Bold"};

std::vector<unsigned char> readFile(const std::string& path) {
  std::ifstream file{path, std::ios::binary};
  return {std::istreambuf_iterator<char>{file}, {}};
}

void writeGlyph(const stbtt_fontinfo& font, char character) {
  int advance = 0;
  int bearing = 0;
  stbtt_GetCodepointHMetrics(&font, character, &advance, &bearing);
  int left = 0;
  int top = 0;
  int right = 0;
  int bottom = 0;
  stbtt_GetCodepointBox(&font, character, &left, &bottom, &right, &top);
  const float height = static_cast<float>(top - bottom);

  // Each axis gets its own scale, so the glyph fills the grid.
  constexpr int kPixels = kGridSize * kCellPixels;
  const float scaleX = kPixels / static_cast<float>(right - left);
  const float scaleY = kPixels / height;
  int width = 0;
  int rows = 0;
  int offsetX = 0;
  int offsetY = 0;
  unsigned char* bitmap = stbtt_GetCodepointBitmap(&font, scaleX, scaleY, character, &width, &rows,
                                                   &offsetX, &offsetY);
  std::cout << "    {'" << character << "', " << static_cast<float>(right - left) / height << "F, "
            << static_cast<float>(bearing) / height << "F, " << static_cast<float>(advance) / height
            << "F,\n";
  for (int row = 0; row < kGridSize; ++row) {
    std::cout << "     \"";
    for (int column = 0; column < kGridSize; ++column) {
      int sum = 0;
      for (int y = row * kCellPixels; y < std::min(rows, (row + 1) * kCellPixels); ++y) {
        for (int x = column * kCellPixels; x < std::min(width, (column + 1) * kCellPixels); ++x) {
          sum += bitmap[y * width + x];
        }
      }
      std::cout << (sum * 9 + 255 * kCellPixels * kCellPixels / 2) / (255 * kCellPixels * kCellPixels);
    }
    std::cout << (row + 1 == kGridSize ? "\"},\n" : "\"\n");
  }
  stbtt_FreeBitmap(bitmap, nullptr);
}

}

int main() {
  std::cout << "#pragma once\n\n"
               "// Made by core/glyphs/make_glyphs.cpp from the DejaVu 2.37 fonts. Do not edit.\n\n"
               "namespace butir::scanner {\n\n"
               "// `pixels` is the glyph stretched to fill 16 rows of 16 cells, from 0 to 9. The other\n"
               "// numbers are relative to the height of the glyph.\n"
               "struct GlyphShape {\n"
               "  char character;\n  float width;\n  float bearing;\n  float advance;\n"
               "  const char* pixels;\n};\n\n"
               "inline constexpr int kGlyphGrid = "
            << kGridSize << ";\n\ninline constexpr GlyphShape kGlyphShapes[] = {\n";
  for (const char* name : kFonts) {
    const std::vector<unsigned char> data =
        readFile(std::string{DEJAVU_FOLDER} + "/" + name + ".ttf");
    stbtt_fontinfo font;
    if (data.empty() || stbtt_InitFont(&font, data.data(), 0) == 0) {
      std::cerr << "Cannot read " << name << "\n";
      return 1;
    }
    for (const char character : kCharacters) writeGlyph(font, character);
  }
  std::cout << "};\n\n}\n";
  return 0;
}
