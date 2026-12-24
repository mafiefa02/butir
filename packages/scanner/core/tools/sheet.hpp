#pragma once

#include "layout_file.hpp"
#include "photo.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace butir::tools {

std::string_view nameOf(Condition condition);
std::optional<Condition> conditionNamed(std::string_view name);

// A photo of a made-up page and the truth about it.
struct Sheet {
  ColorImage photo;
  int jpegQuality;
  LayoutFile truth;
};

// Makes sheet number `index` of a series. The styles, conditions and marks take turns, so
// that a long series has an equal share of every combination.
Sheet makeSheet(std::uint64_t seed, int index);

// The photos of one form, as a teacher and a class would make them.
enum class SetPhoto {
  // The photo that the saved layout comes from. Every second one is filled in already.
  kFirst,
  // The same form filled in by other students, in every condition that can be read.
  kFlat,
  kTilt,
  kShadow,
  kDim,
  kBlur,
  kPhotocopy,
  kPhone,
  kTurned,
  // What must be rejected.
  kCutOff,
  kShorterVersion,
  kOtherPage,
};

inline constexpr std::array kSetPhotos{
    SetPhoto::kFirst, SetPhoto::kFlat,       SetPhoto::kTilt,  SetPhoto::kShadow,
    SetPhoto::kDim,   SetPhoto::kBlur,       SetPhoto::kPhotocopy, SetPhoto::kPhone,
    SetPhoto::kTurned, SetPhoto::kCutOff, SetPhoto::kShorterVersion, SetPhoto::kOtherPage};

std::string_view nameOf(SetPhoto photo);

// Makes one photo of form number `index` of a series. The styles take turns, as in makeSheet.
Sheet makeSetPhoto(std::uint64_t seed, int index, SetPhoto photo);

}
