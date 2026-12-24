#include "HybridScanner.hpp"

#include "butir/scanner.hpp"

namespace margelo::nitro::butirscanner {

std::string HybridScanner::getCoreVersion() { return std::string{butir::scanner::coreVersion()}; }

} // namespace margelo::nitro::butirscanner
