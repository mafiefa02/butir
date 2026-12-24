#pragma once

#include <cstddef>
#include <vector>

namespace butir::scanner {

template <typename T>
struct Raster {
  int width = 0;
  int height = 0;
  std::vector<T> pixels;

  Raster() = default;
  Raster(int w, int h, T value = T{})
      : width(w),
        height(h),
        pixels(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), value) {}

  T* row(int y) {
    return pixels.data() + static_cast<std::ptrdiff_t>(y) * width;
  }
  const T* row(int y) const {
    return pixels.data() + static_cast<std::ptrdiff_t>(y) * width;
  }
  T& at(int x, int y) { return row(y)[x]; }
  T at(int x, int y) const { return row(y)[x]; }
};

}
