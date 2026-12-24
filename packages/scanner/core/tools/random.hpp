#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numbers>
#include <random>

namespace butir::tools {

// The standard distributions give different numbers on macOS and Ubuntu, so this class
// has its own. Compilers may also evaluate function arguments in any order. Never draw two
// numbers inside one call or one sum, only in separate statements or in braces.
class Random {
 public:
  explicit Random(std::uint64_t seed) : engine_{seed} {}

  double uniform(double low, double high) {
    return low + (high - low) * static_cast<double>(engine_() >> 11) * 0x1.0p-53;
  }

  int integer(int low, int high) {
    return low + static_cast<int>(engine_() % static_cast<std::uint64_t>(high - low + 1));
  }

  bool chance(double probability) { return uniform(0, 1) < probability; }

  double sign() { return chance(0.5) ? 1 : -1; }

  double normal() {
    const double radius = std::sqrt(-2 * std::log(1 - uniform(0, 1)));
    return radius * std::cos(2 * std::numbers::pi * uniform(0, 1));
  }

  template <typename List>
  const auto& pick(const List& list) {
    return list[static_cast<std::size_t>(integer(0, static_cast<int>(std::size(list)) - 1))];
  }

  std::uint64_t bits() { return engine_(); }

 private:
  std::mt19937_64 engine_;
};

// Repeatable noise for a grid position, from 0 to 1.
inline double noiseAt(std::uint64_t seed, std::int64_t x, std::int64_t y) {
  std::uint64_t hash = seed ^ (static_cast<std::uint64_t>(x) * 0x9E3779B97F4A7C15u) ^
                       (static_cast<std::uint64_t>(y) * 0xC2B2AE3D27D4EB4Fu);
  hash = (hash ^ (hash >> 30)) * 0xBF58476D1CE4E5B9u;
  hash = (hash ^ (hash >> 27)) * 0x94D049BB133111EBu;
  return static_cast<double>((hash ^ (hash >> 31)) >> 11) * 0x1.0p-53;
}

// The same noise blended between grid positions, for clouds, wood and faded print.
inline double smoothNoise(std::uint64_t seed, double x, double y) {
  const double left = std::floor(x);
  const double top = std::floor(y);
  const auto column = static_cast<std::int64_t>(left);
  const auto row = static_cast<std::int64_t>(top);
  const auto ease = [](double t) { return t * t * (3 - 2 * t); };
  const double across = ease(x - left);
  const double down = ease(y - top);
  const double upper = std::lerp(noiseAt(seed, column, row), noiseAt(seed, column + 1, row), across);
  const double lower =
      std::lerp(noiseAt(seed, column, row + 1), noiseAt(seed, column + 1, row + 1), across);
  return std::lerp(upper, lower, down);
}

}
