#pragma once
#include "entities/Colour.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
namespace Rpx::Hoi4 {
inline Fwg::Gfx::Colour waterColour(double depth, double latitude, double south,
                                    double north, double maximumDepth) {
  if (!std::isfinite(depth) || !std::isfinite(latitude) ||
      !std::isfinite(south) || !std::isfinite(north) || south < -90 ||
      north > 90 || south >= north || latitude < south || latitude > north ||
      !std::isfinite(maximumDepth) || maximumDepth <= 0)
    throw std::invalid_argument("Invalid HOI4 water color inputs");
  constexpr std::array<double, 3> equatorialShallow{112, 172, 210},
      polarShallow{74, 138, 214};
  constexpr std::array<double, 3> equatorialDeep{14, 19, 49},
      polarDeep{12, 16, 55};
  constexpr double halfTransitionDepthMeters = 1000;
  const double l = latitude == 0 ? 0
                                 : std::clamp(latitude > 0 ? latitude / north
                                                           : latitude / south,
                                              0.0, 1.0);
  const double d = std::clamp(depth, 0.0, maximumDepth),
               h = halfTransitionDepthMeters;
  // Normalized form of d*(D-H)/(H*D+d*(D-2H)), avoiding large products.
  const double r = d / maximumDepth, a = h / maximumDepth;
  const double t =
      maximumDepth > 2 * h ? r * (1 - a) / (a * (1 - r) + r * (1 - a)) : r;
  std::array<unsigned char, 3> rgb{};
  for (std::size_t i = 0; i < 3; ++i)
    rgb[i] = static_cast<unsigned char>(std::lround(
        std::lerp(std::lerp(equatorialShallow[i], polarShallow[i], l),
                  std::lerp(equatorialDeep[i], polarDeep[i], l), t)));
  return {rgb[0], rgb[1], rgb[2]};
}
} // namespace Rpx::Hoi4
