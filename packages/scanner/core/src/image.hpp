#pragma once

#include "butir/layout.hpp"
#include "geometry.hpp"
#include "raster.hpp"

#include <cstdint>

namespace butir::scanner {

// Printed ink with the paper brightness divided away. 0 is paper and 255 is black.
struct InkImage {
  Raster<std::uint8_t> darkness;
  // The brightness of the paper, much smaller than the image.
  Raster<std::uint8_t> paper;
  // How dark solid print is, and how dark clean paper gets by chance.
  double inkLevel = 0;
  double noiseLevel = 0;
  // The darkness that the sharpest edges gain from one pixel to the next.
  double sharpestStep = 0;

  double threshold() const;
  // False if the print is too faint, too blurred or too noisy to read letters.
  bool isReadable() const;
};

// Averages the photo down until its long side fits. Smaller photos keep their size.
Raster<std::uint8_t> shrink(const GrayImageView& photo, int longSide);

InkImage separateInk(const Raster<std::uint8_t>& gray);

// Redraws the image so that the pixel at p comes from `toSource` applied to p.
Raster<std::uint8_t> warp(const Raster<std::uint8_t>& image, const Homography& toSource,
                          int width, int height);

Raster<std::uint8_t> rotateQuarter(const Raster<std::uint8_t>& image);

// The value between pixels. Outside the image it is 0.
inline double sample(const Raster<std::uint8_t>& image, double x, double y) {
  if (!(x >= 0.5 && y >= 0.5 && x < image.width - 0.5 && y < image.height - 0.5)) return 0;
  const int x0 = static_cast<int>(x - 0.5);
  const int y0 = static_cast<int>(y - 0.5);
  const double fx = x - 0.5 - x0;
  const double fy = y - 0.5 - y0;
  const std::uint8_t* a = image.row(y0) + x0;
  const std::uint8_t* b = a + image.width;
  return (a[0] * (1 - fx) + a[1] * fx) * (1 - fy) + (b[0] * (1 - fx) + b[1] * fx) * fy;
}

}
