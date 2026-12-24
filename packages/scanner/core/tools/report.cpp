#include "report.hpp"

#include <algorithm>
#include <cstdio>
#include <iostream>

namespace butir::tools {

void printTable(const std::string& title, const std::vector<Row>& rows, Align align) {
  std::vector<std::size_t> widths(rows.front().size());
  for (const Row& row : rows) {
    for (std::size_t i = 0; i < row.size(); ++i) widths[i] = std::max(widths[i], row[i].size());
  }
  std::cout << '\n' << title << '\n';
  for (const Row& row : rows) {
    std::string line = "  ";
    for (std::size_t i = 0; i < row.size(); ++i) {
      const std::string pad(widths[i] - row[i].size(), ' ');
      if (i > 0) line += "  ";
      line += i == 0 || align == Align::kLeft ? row[i] + pad : pad + row[i];
    }
    std::cout << line << '\n';
  }
}

std::string percent(int part, int whole) {
  if (whole == 0) return "-";
  char text[32];
  std::snprintf(text, sizeof text, "%.1f%%", 100.0 * part / whole);
  return text;
}

}
