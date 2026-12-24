#include "sections.hpp"

#include "geometry.hpp"

#include <algorithm>
#include <cmath>

namespace butir::scanner {

namespace {

// How far the options of one section may be out of line, in box widths.
constexpr double kInLine = 0.3;

bool isInLine(const Question& a, const Question& b) {
  const double most = kInLine * widthOf(a.options.front());
  return a.options.size() == b.options.size() &&
         std::abs(centerOf(a.options.front()).x - centerOf(b.options.front()).x) < most &&
         std::abs(centerOf(a.options.back()).x - centerOf(b.options.back()).x) < most;
}

}

std::vector<Section> findSections(const std::vector<Question>& questions) {
  std::vector<Section> sections;
  for (std::size_t i = 0; i < questions.size(); ++i) {
    if (questions[i].options.empty()) continue;
    const auto found = std::find_if(sections.begin(), sections.end(), [&](const Section& section) {
      return isInLine(questions[section.questions.back()], questions[i]);
    });
    if (found != sections.end()) {
      found->questions.push_back(i);
    } else {
      sections.push_back({{i}});
    }
  }
  const auto heightOf = [&](std::size_t i) { return centerOf(questions[i].options.front()).y; };
  for (Section& section : sections) {
    std::vector<std::size_t>& rows = section.questions;
    std::sort(rows.begin(), rows.end(), [&](std::size_t a, std::size_t b) { return heightOf(a) < heightOf(b); });
    const std::vector<Box>& options = questions[rows.front()].options;
    if (options.size() > 1) {
      section.optionStep = (centerOf(options.back()).x - centerOf(options.front()).x) / static_cast<double>(options.size() - 1);
    }
    for (std::size_t i = 1; i < rows.size(); ++i) {
      const double step = heightOf(rows[i]) - heightOf(rows[i - 1]);
      section.rowStep = i == 1 ? step : std::min(section.rowStep, step);
      section.widestRowStep = std::max(section.widestRowStep, step);
    }
  }
  return sections;
}

}
