#pragma once

#include "HybridScannerSpec.hpp"

#include <string>

namespace margelo::nitro::butirscanner {

class HybridScanner : public HybridScannerSpec {
public:
  HybridScanner() : HybridObject(TAG) {}

  std::string getCoreVersion() override;
};

} // namespace margelo::nitro::butirscanner
