#pragma once

#include <string>
#include <vector>

namespace butir::tools {

using Row = std::vector<std::string>;

enum class Align { kLeft, kRight };

// Prints the rows with even columns. The first column is always aligned to the left.
void printTable(const std::string& title, const std::vector<Row>& rows, Align align = Align::kRight);

std::string percent(int part, int whole);

}
