#pragma once

#include "image.hpp"
#include "random.hpp"

#include <array>
#include <span>

namespace butir::tools {

enum class Condition { kFlat, kTilt, kShadow, kDim, kBlur, kPhotocopy, kPhone, kTurned, kCutOff };

inline constexpr std::array kConditions{Condition::kFlat,      Condition::kTilt,  Condition::kShadow,
                                        Condition::kDim,       Condition::kBlur,  Condition::kPhotocopy,
                                        Condition::kPhone,     Condition::kTurned, Condition::kCutOff};

// Where each position on the flat page lands in the photo.
class Warp {
 public:
  using Matrix = std::array<double, 9>;

  // `curl` is how far the paper bulges down in the middle, in page pixels.
  Warp(const Matrix& pageToPhoto, double pageWidth, double curl);

  scanner::Point toPhoto(scanner::Point page) const;
  scanner::Point toPage(scanner::Point photo) const;
  // The same warp, moved in the photo.
  Warp movedBy(double x, double y) const;

 private:
  double bulgeAt(double pageX) const;

  Matrix pageToPhoto_;
  Matrix photoToPage_;
  double pageWidth_;
  double curl_;
};

struct Photo {
  ColorImage image;
  Warp warp;
  int jpegQuality;
};

// Photographs a flat page. `answers` are the option centres, which the cut-off condition
// uses to miss some of them. Without them it misses a part of the page.
Photo takePhoto(const ColorImage& page, Condition condition, std::span<const scanner::Point> answers,
                Random& random);

}
