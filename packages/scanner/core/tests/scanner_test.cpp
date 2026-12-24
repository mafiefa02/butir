#include "butir/scanner.hpp"

#include <iostream>
#include <regex>
#include <string>

int main() {
  const std::string version{butir::scanner::coreVersion()};
  if (!std::regex_match(version, std::regex{R"(\d+\.\d+\.\d+)"})) {
    std::cerr << "coreVersion() must look like 1.2.3, got \"" << version << "\"\n";
    return 1;
  }
  return 0;
}
