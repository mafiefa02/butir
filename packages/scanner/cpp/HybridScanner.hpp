#pragma once

#include "HybridScannerSpec.hpp"

#include <memory>
#include <string>
#include <variant>

namespace margelo::nitro::butirscanner {

class HybridScanner : public HybridScannerSpec {
public:
  HybridScanner() : HybridObject(TAG) {}

  std::string getCoreVersion() override;
  std::shared_ptr<Promise<std::variant<LayoutFound, LayoutUnsure, LayoutNotFound>>>
  detectLayout(const std::string& photoPath) override;
};

}
