#pragma once

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace butir::tools {

// The words after a program's name: plain values in order, and options such as --seed 3.
class Arguments {
 public:
  Arguments(int count, char** words, std::span<const std::string_view> knownOptions) {
    for (int i = 1; i < count; ++i) {
      const std::string word = words[i];
      if (!word.starts_with("--")) {
        values_.push_back(word);
        continue;
      }
      if (std::ranges::find(knownOptions, std::string_view{word}) == knownOptions.end()) {
        throw std::runtime_error("Unknown option " + word);
      }
      if (i + 1 == count) throw std::runtime_error("The option " + word + " needs a value");
      options_[word] = words[++i];
    }
  }

  const std::vector<std::string>& values() const { return values_; }

  const std::string* option(const std::string& name) const {
    const auto found = options_.find(name);
    return found == options_.end() ? nullptr : &found->second;
  }

  std::uint64_t number(const std::string& name, std::uint64_t fallback) const {
    const std::string* text = option(name);
    if (text == nullptr) return fallback;
    std::uint64_t value = 0;
    const char* end = text->data() + text->size();
    const auto [stop, error] = std::from_chars(text->data(), end, value);
    if (error != std::errc{} || stop != end) throw std::runtime_error(name + " needs a whole number, not " + *text);
    return value;
  }

 private:
  std::vector<std::string> values_;
  std::map<std::string, std::string> options_;
};

// Runs a program and turns an exception into a message and exit code 1.
template <typename Program>
int runProgram(Program program) {
  try {
    return program();
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << '\n';
    return 1;
  }
}

}
