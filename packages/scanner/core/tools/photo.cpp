#include "photo.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <vector>

namespace butir::tools {

namespace {

using scanner::Point;
using Matrix = Warp::Matrix;

Matrix multiply(const Matrix& a, const Matrix& b) {
  Matrix product{};
  for (std::size_t row = 0; row < 3; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      for (std::size_t i = 0; i < 3; ++i) product[3 * row + column] += a[3 * row + i] * b[3 * i + column];
    }
  }
  return product;
}

// The inverse up to a scale, which is enough for a perspective matrix.
Matrix invert(const Matrix& m) {
  return {m[4] * m[8] - m[5] * m[7], m[2] * m[7] - m[1] * m[8], m[1] * m[5] - m[2] * m[4],
          m[5] * m[6] - m[3] * m[8], m[0] * m[8] - m[2] * m[6], m[2] * m[3] - m[0] * m[5],
          m[3] * m[7] - m[4] * m[6], m[1] * m[6] - m[0] * m[7], m[0] * m[4] - m[1] * m[3]};
}

Point project(const Matrix& m, Point p) {
  const double w = m[6] * p.x + m[7] * p.y + m[8];
  return {(m[0] * p.x + m[1] * p.y + m[2]) / w, (m[3] * p.x + m[4] * p.y + m[5]) / w};
}

Matrix scaleAndMove(double scale, double x, double y) { return {scale, 0, x, 0, scale, y, 0, 0, 1}; }

Matrix rotation(double angle) {
  const double c = std::cos(angle);
  const double s = std::sin(angle);
  return {c, -s, 0, s, c, 0, 0, 0, 1};
}

constexpr double radians(double degrees) { return degrees * std::numbers::pi / 180; }

struct CameraAngle {
  // The angle of the page in the photo, and how far the phone leans over it. In radians.
  double roll = 0;
  double pitch = 0;
  double yaw = 0;
  // The part of the photo that stays free around the paper. Below 0 the paper runs out.
  double margin = 0;
  double curl = 0;
};

enum class Desk { kScanner, kWood, kPlain };

struct Shade {
  // A thick rounded line, such as an arm or a phone, in parts of the photo width.
  Point from;
  Point to;
  double radius;
  double softness;
  double depth;
};

// What the camera and the light do to the picture. Blur sizes are in pixels of a photo
// 1600 pixels wide, brightness is 1 for paper that comes out white.
struct Light {
  double exposure = 0.93;
  double haze = 0;
  double slopeX = 0;
  double slopeY = 0;
  double vignette = 0;
  std::array<double, 3> cast{1, 1, 1};
  double noise = 1.5;
  double focusBlur = 0.55;
  double motionBlur = 0;
  double motionAngle = 0;
  std::vector<Shade> shades;
};

struct Shot {
  CameraAngle angle;
  Light light;
  Desk desk = Desk::kPlain;
};

void leanCamera(CameraAngle& angle, double maxRoll, double maxLean, Random& random) {
  angle.roll = radians(random.uniform(-maxRoll, maxRoll));
  angle.pitch = radians(random.uniform(-maxLean, maxLean));
  angle.yaw = radians(random.uniform(-maxLean, maxLean));
}

Shade chooseShade(Random& random) {
  // An arm or a phone that comes in from one side.
  const double angle = random.uniform(0, 2 * std::numbers::pi);
  const Point tip{random.uniform(0.2, 0.8), random.uniform(0.2, 0.85)};
  return {
      .from = {tip.x + 2 * std::cos(angle), tip.y + 2 * std::sin(angle)},
      .to = tip,
      .radius = random.uniform(0.1, 0.24),
      .softness = random.chance(0.5) ? random.uniform(0.004, 0.015) : random.uniform(0.05, 0.16),
      .depth = random.uniform(0.3, 0.6),
  };
}

// Ordinary indoor light. Every condition except a flat scan starts from it.
Light chooseRoomLight(Random& random) {
  Light light;
  light.exposure = random.uniform(0.82, 0.96);
  light.slopeX = random.uniform(-0.12, 0.12);
  light.slopeY = random.uniform(-0.12, 0.12);
  light.vignette = random.uniform(0, 0.12);
  const double warmth = random.uniform(-0.03, 0.07);
  light.cast = {1 + warmth / 2, 1, 1 - warmth};
  light.noise = random.uniform(1.5, 3.5);
  light.focusBlur = random.uniform(0.5, 0.8);
  return light;
}

Shot chooseShot(Condition condition, Random& random) {
  Shot shot;
  if (condition == Condition::kFlat) {
    shot.angle.roll = radians(random.uniform(-0.6, 0.6));
    shot.desk = Desk::kScanner;
    return shot;
  }
  shot.desk = random.chance(0.6) ? Desk::kWood : Desk::kPlain;
  shot.light = chooseRoomLight(random);
  shot.angle.margin = random.uniform(-0.01, 0.05);
  leanCamera(shot.angle, 2, 4, random);

  switch (condition) {
    case Condition::kFlat:
    case Condition::kPhotocopy:
      break;
    case Condition::kTilt:
      leanCamera(shot.angle, 12, 24, random);
      shot.angle.margin = random.uniform(0, 0.05);
      break;
    case Condition::kShadow: {
      const int count = random.integer(1, 2);
      for (int i = 0; i < count; ++i) shot.light.shades.push_back(chooseShade(random));
      break;
    }
    case Condition::kDim:
      shot.light.exposure = random.uniform(0.3, 0.5);
      shot.light.haze = random.uniform(0.04, 0.12);
      shot.light.vignette = random.uniform(0.1, 0.35);
      shot.light.cast = {1.08, 0.95, random.uniform(0.6, 0.8)};
      shot.light.noise = random.uniform(5, 10);
      shot.light.focusBlur = random.uniform(0.7, 1.1);
      break;
    case Condition::kBlur:
      if (random.chance(0.5)) {
        shot.light.focusBlur = random.uniform(1.3, 2.3);
      } else {
        shot.light.focusBlur = random.uniform(0.7, 1.2);
        shot.light.motionBlur = random.uniform(3, 8);
        shot.light.motionAngle = random.uniform(0, std::numbers::pi);
      }
      break;
    case Condition::kPhone:
      leanCamera(shot.angle, 6, 13, random);
      shot.angle.margin = random.uniform(0.02, 0.09);
      shot.angle.curl = random.uniform(-0.015, 0.015);
      shot.light.exposure = random.uniform(0.6, 0.9);
      shot.light.haze = random.uniform(0, 0.05);
      shot.light.slopeX = random.uniform(-0.25, 0.25);
      shot.light.slopeY = random.uniform(-0.25, 0.25);
      shot.light.noise = random.uniform(2, 5);
      shot.light.focusBlur = random.uniform(0.6, 1.2);
      if (random.chance(0.5)) shot.light.shades.push_back(chooseShade(random));
      break;
    case Condition::kTurned:
      leanCamera(shot.angle, 4, 8, random);
      shot.angle.roll += radians(random.pick(std::array{90, 180, 270}));
      break;
    case Condition::kCutOff:
      leanCamera(shot.angle, 4, 8, random);
      shot.angle.margin = random.uniform(-0.12, 0.03);
      break;
  }
  return shot;
}

// Fits the page into the photo. The camera stands about two page heights away.
Warp aim(const ColorImage& page, const CameraAngle& angle, int width, int height) {
  constexpr double kDistance = 2;
  const double scale = 1.0 / std::max(page.width, page.height);
  const Matrix centred = scaleAndMove(scale, -scale * page.width / 2, -scale * page.height / 2);
  const double cp = std::cos(angle.pitch);
  const double sp = std::sin(angle.pitch);
  const double cy = std::cos(angle.yaw);
  const double sy = std::sin(angle.yaw);
  const Matrix lean{cy, 0, 0, sp * sy, cp, 0, -cp * sy, sp, kDistance};
  const Matrix seen = multiply(rotation(angle.roll), multiply(lean, centred));

  const double curl = angle.curl * page.height;
  const Warp unscaled{seen, static_cast<double>(page.width), curl};
  Point low{std::numeric_limits<double>::max(), std::numeric_limits<double>::max()};
  Point high{std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest()};
  for (const double x : {0.0, 0.5, 1.0}) {
    for (const double y : {0.0, 1.0}) {
      const Point p = unscaled.toPhoto({x * page.width, y * page.height});
      low = {std::min(low.x, p.x), std::min(low.y, p.y)};
      high = {std::max(high.x, p.x), std::max(high.y, p.y)};
    }
  }
  const double share = 1 - 2 * angle.margin;
  const double fit = share * std::min(width / (high.x - low.x), height / (high.y - low.y));
  const Matrix place = scaleAndMove(fit, width / 2.0 - fit * (low.x + high.x) / 2,
                                    height / 2.0 - fit * (low.y + high.y) / 2);
  return {multiply(place, seen), static_cast<double>(page.width), curl};
}

// Moves the photo sideways, so that its edge runs through the answers.
Point chooseCut(const Warp& warp, std::span<const Point> answers, int width, int height, Random& random) {
  const int side = random.integer(0, 3);
  const bool acrossWidth = side < 2;
  const bool atEnd = side % 2 == 0;
  double low = std::numeric_limits<double>::max();
  double high = std::numeric_limits<double>::lowest();
  for (const Point answer : answers) {
    const Point p = warp.toPhoto(answer);
    low = std::min(low, acrossWidth ? p.x : p.y);
    high = std::max(high, acrossWidth ? p.x : p.y);
  }
  const double missed = random.uniform(0.03, 0.4);
  const double move = atEnd ? (acrossWidth ? width : height) - std::lerp(high, low, missed)
                            : -std::lerp(low, high, missed);
  return acrossWidth ? Point{move, 0} : Point{0, move};
}

// Copies the page on an old machine: faded, speckled and nearly black and white.
ColorImage photocopy(const ColorImage& page, Random& random) {
  const GrayImage gray = toGray(page);
  ColorImage copy{page.width, page.height, Color{250, 250, 250}};
  const std::uint64_t seed = random.bits();
  const double unit = page.width / 210.0;
  const double fading = random.uniform(0.15, 0.45);
  const double darkEdge = random.chance(0.6) ? random.uniform(2, 7) * unit : 0;
  const double speckles = random.uniform(0.0002, 0.0012);
  // A lighter pencil or a colored pen fades more than print does.
  const double threshold = random.uniform(120, 165);
  const auto at = [&](int x, int y) {
    const int column = std::clamp(x, 0, page.width - 1);
    const int row = std::clamp(y, 0, page.height - 1);
    return static_cast<double>(gray.pixels[static_cast<std::size_t>(row) * static_cast<std::size_t>(page.width) +
                                           static_cast<std::size_t>(column)]);
  };
  for (int y = 0; y < page.height; ++y) {
    for (int x = 0; x < page.width; ++x) {
      double level = (4 * at(x, y) + at(x - 1, y) + at(x + 1, y) + at(x, y - 1) + at(x, y + 1)) / 8;
      const double cloud = smoothNoise(seed, x / (35 * unit), y / (35 * unit));
      level += 160 * fading * (cloud - 0.35) + 50 * (noiseAt(seed + 1, x, y) - 0.5);
      if (darkEdge > 0) {
        const double wobble = 0.6 + 0.8 * smoothNoise(seed + 2, y / (6 * unit), 0);
        level -= 190 * std::exp(-x / (darkEdge * wobble));
      }
      double tone = 245 * std::clamp((level - threshold) / 60 + 0.5, 0.0, 1.0);
      // Specks of toner are two or three pixels wide.
      if (noiseAt(seed + 3, x / 2, y / 2) < speckles) tone = 40;
      tone = std::max(tone, 25 + 60 * fading * cloud);
      const auto value = static_cast<std::uint8_t>(tone);
      std::fill_n(copy.at(x, y), 3, value);
    }
  }
  return copy;
}

// One color of the photo while it is developed, from 0 to 255.
using Plane = std::vector<float>;

class Developer {
 public:
  Developer(int width, int height) : width_{width}, height_{height} {
    for (Plane& plane : planes_) plane.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
  }

  void set(int x, int y, const std::array<double, 3>& color) {
    for (std::size_t i = 0; i < 3; ++i) planes_[i][index(x, y)] = static_cast<float>(color[i]);
  }

  void blurFocus(double sigma) {
    const int reach = static_cast<int>(std::ceil(3 * sigma));
    std::vector<float> weights;
    double total = 0;
    for (int i = -reach; i <= reach; ++i) total += std::exp(-i * i / (2 * sigma * sigma));
    for (int i = -reach; i <= reach; ++i) {
      weights.push_back(static_cast<float>(std::exp(-i * i / (2 * sigma * sigma)) / total));
    }
    std::vector<Point> across;
    std::vector<Point> down;
    for (int i = -reach; i <= reach; ++i) {
      across.push_back({double(i), 0});
      down.push_back({0, double(i)});
    }
    average(across, weights);
    average(down, weights);
  }

  void blurMotion(double length, double angle) {
    const int count = std::max(2, static_cast<int>(std::lround(length)) + 1);
    std::vector<Point> steps;
    for (int i = 0; i < count; ++i) {
      const double along = length * (static_cast<double>(i) / (count - 1) - 0.5);
      steps.push_back({std::round(along * std::cos(angle)), std::round(along * std::sin(angle))});
    }
    average(steps, std::vector<float>(steps.size(), 1.0f / static_cast<float>(count)));
  }

  ColorImage develop(double noise, Random& random) const {
    // Noise from a table, because drawing a number for each pixel is slow.
    std::array<double, 4096> normals{};
    for (double& normal : normals) normal = noise * random.normal();
    ColorImage image{width_, height_, Color{0, 0, 0}};
    for (std::size_t i = 0; i < planes_[0].size(); ++i) {
      const std::uint64_t bits = random.bits();
      const double shared = normals[bits & 4095];
      for (std::size_t channel = 0; channel < 3; ++channel) {
        const double own = 0.5 * normals[(bits >> (12 * (channel + 1))) & 4095];
        const double value = planes_[channel][i] + shared + own;
        image.pixels[3 * i + channel] = static_cast<std::uint8_t>(std::clamp(value + 0.5, 0.0, 255.0));
      }
    }
    return image;
  }

 private:
  std::size_t index(int x, int y) const {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x);
  }

  // Replaces each pixel by the weighted average of the pixels at `steps` around it.
  void average(const std::vector<Point>& steps, const std::vector<float>& weights) {
    int reachX = 0;
    for (const Point step : steps) reachX = std::max(reachX, std::abs(static_cast<int>(step.x)));
    Plane result(planes_[0].size());
    for (Plane& plane : planes_) {
      std::ranges::fill(result, 0.0f);
      for (std::size_t i = 0; i < steps.size(); ++i) {
        const int dx = static_cast<int>(steps[i].x);
        const int dy = static_cast<int>(steps[i].y);
        const float weight = weights[i];
        for (int y = 0; y < height_; ++y) {
          const float* source = &plane[index(0, std::clamp(y + dy, 0, height_ - 1))];
          float* target = &result[index(0, y)];
          for (int x = 0; x < reachX; ++x) target[x] += weight * source[std::clamp(x + dx, 0, width_ - 1)];
          for (int x = reachX; x < width_ - reachX; ++x) target[x] += weight * source[x + dx];
          for (int x = width_ - reachX; x < width_; ++x) {
            target[x] += weight * source[std::clamp(x + dx, 0, width_ - 1)];
          }
        }
      }
      std::swap(plane, result);
    }
  }

  int width_;
  int height_;
  std::array<Plane, 3> planes_;
};

class Scene {
 public:
  Scene(const ColorImage& page, Desk desk, Random& random) : page_{page}, desk_{desk}, seed_{random.bits()} {
    constexpr std::array kWoods{Color{150, 108, 70}, Color{96, 66, 46}, Color{190, 156, 112}};
    constexpr std::array kPlains{Color{70, 74, 80}, Color{196, 198, 196}, Color{60, 92, 76}, Color{152, 40, 44}};
    color_ = desk == Desk::kScanner ? Color{246, 246, 246}
             : desk == Desk::kWood  ? random.pick(kWoods)
                                    : random.pick(kPlains);
  }

  // The color at a position of the page. Outside the page it is the desk.
  std::array<double, 3> at(Point p) const {
    return isOnPage(p, 0) ? pageAt(p) : deskAt(p);
  }

  bool isOnPage(Point p, double margin) const {
    return p.x >= -margin && p.y >= -margin && p.x <= page_.width + margin && p.y <= page_.height + margin;
  }

  std::array<double, 3> deskAt(Point p) const {
    const double outside = std::hypot(std::max({-p.x, p.x - page_.width, 0.0}),
                                      std::max({-p.y, p.y - page_.height, 0.0}));
    const double unit = page_.width / 210.0;
    double shade = 1;
    if (desk_ == Desk::kWood) {
      shade = 0.8 + 0.35 * smoothNoise(seed_, p.x / (30 * unit), p.y / (1.2 * unit));
    } else if (desk_ == Desk::kPlain) {
      shade = 0.92 + 0.12 * smoothNoise(seed_, p.x / (8 * unit), p.y / (8 * unit));
    }
    // The paper throws a thin shadow on the desk.
    shade *= 1 - (desk_ == Desk::kScanner ? 0.12 : 0.45) * std::exp(-outside / (1.2 * unit));
    return {color_.red * shade, color_.green * shade, color_.blue * shade};
  }

 private:
  std::array<double, 3> pageAt(Point p) const {
    const double x = std::clamp(p.x - 0.5, 0.0, page_.width - 1.001);
    const double y = std::clamp(p.y - 0.5, 0.0, page_.height - 1.001);
    const int column = static_cast<int>(x);
    const int row = static_cast<int>(y);
    const double across = x - column;
    const double down = y - row;
    const std::uint8_t* upper = page_.at(column, row);
    const std::uint8_t* lower = page_.at(column, row + 1);
    std::array<double, 3> color{};
    for (std::size_t i = 0; i < 3; ++i) {
      color[i] = (1 - down) * ((1 - across) * upper[i] + across * upper[i + 3]) +
                 down * ((1 - across) * lower[i] + across * lower[i + 3]);
    }
    return color;
  }

  const ColorImage& page_;
  Desk desk_;
  std::uint64_t seed_;
  Color color_;
};

double brightnessAt(const Light& light, double x, double y, double heightShare) {
  const double fromMiddleX = x - 0.5;
  const double fromMiddleY = y - heightShare / 2;
  double brightness = light.exposure * (1 + light.slopeX * 2 * (x - 0.5) + light.slopeY * 2 * (y / heightShare - 0.5)) *
                      (1 - light.vignette * 2 * (fromMiddleX * fromMiddleX + fromMiddleY * fromMiddleY));
  for (const Shade& shade : light.shades) {
    const double dx = shade.to.x - shade.from.x;
    const double dy = shade.to.y - shade.from.y;
    const double t = std::clamp(((x - shade.from.x) * dx + (y - shade.from.y) * dy) / (dx * dx + dy * dy), 0.0, 1.0);
    const double distance = std::hypot(x - shade.from.x - t * dx, y - shade.from.y - t * dy) - shade.radius;
    const double lit = std::clamp(distance / shade.softness + 0.5, 0.0, 1.0);
    brightness *= 1 - shade.depth * (1 - lit * lit * (3 - 2 * lit));
  }
  return brightness;
}

}

Warp::Warp(const Matrix& pageToPhoto, double pageWidth, double curl)
    : pageToPhoto_{pageToPhoto}, photoToPage_{invert(pageToPhoto)}, pageWidth_{pageWidth}, curl_{curl} {}

double Warp::bulgeAt(double pageX) const {
  return curl_ == 0 ? 0 : curl_ * std::sin(std::numbers::pi * pageX / pageWidth_);
}

Point Warp::toPhoto(Point page) const { return project(pageToPhoto_, {page.x, page.y + bulgeAt(page.x)}); }

Point Warp::toPage(Point photo) const {
  const Point flat = project(photoToPage_, photo);
  return {flat.x, flat.y - bulgeAt(flat.x)};
}

Warp Warp::movedBy(double x, double y) const {
  return {multiply(scaleAndMove(1, x, y), pageToPhoto_), pageWidth_, curl_};
}

Photo takePhoto(const ColorImage& page, Condition condition, std::span<const Point> answers, Random& random) {
  const Shot shot = chooseShot(condition, random);
  const std::optional<ColorImage> copy =
      condition == Condition::kPhotocopy ? std::optional{photocopy(page, random)} : std::nullopt;

  const int shortSide = random.integer(1500, 2000);
  const bool liesOnItsSide = (std::abs(std::sin(shot.angle.roll)) > 0.7) != (page.width > page.height);
  const double shape = condition == Condition::kFlat
                           ? static_cast<double>(std::max(page.width, page.height)) / std::min(page.width, page.height)
                           : 4.0 / 3;
  const int longSide = static_cast<int>(std::lround(shortSide * shape));
  const int width = liesOnItsSide ? longSide : shortSide;
  const int height = liesOnItsSide ? shortSide : longSide;

  Warp warp = aim(page, shot.angle, width, height);
  if (condition == Condition::kCutOff) {
    const std::array pageArea{Point{page.width * 0.1, page.height * 0.1}, Point{page.width * 0.9, page.height * 0.9}};
    const Point cut = chooseCut(warp, answers.empty() ? std::span<const Point>{pageArea} : answers, width, height, random);
    warp = warp.movedBy(cut.x, cut.y);
  }

  const Scene scene{copy ? *copy : page, shot.desk, random};
  Developer developer{width, height};
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      std::array<double, 3> color{};
      const Point middle = warp.toPage({x + 0.5, y + 0.5});
      if (scene.isOnPage(middle, 4)) {
        // Four samples for each pixel, so that thin lines do not break up.
        for (const double dy : {0.25, 0.75}) {
          for (const double dx : {0.25, 0.75}) {
            const auto sample = scene.at(warp.toPage({x + dx, y + dy}));
            for (std::size_t i = 0; i < 3; ++i) color[i] += sample[i] / 4;
          }
        }
      } else {
        color = scene.deskAt(middle);
      }
      const Light& light = shot.light;
      const double brightness = brightnessAt(light, (x + 0.5) / width, (y + 0.5) / width, static_cast<double>(height) / width);
      for (std::size_t i = 0; i < 3; ++i) {
        color[i] = (color[i] * (1 - light.haze) + 255 * light.haze) * brightness * light.cast[i];
      }
      developer.set(x, y, color);
    }
  }
  const double blurScale = shortSide / 1600.0;
  developer.blurFocus(shot.light.focusBlur * blurScale);
  if (shot.light.motionBlur > 0) developer.blurMotion(shot.light.motionBlur * blurScale, shot.light.motionAngle);
  ColorImage image = developer.develop(shot.light.noise, random);
  return {std::move(image), warp, random.integer(80, 90)};
}

}
