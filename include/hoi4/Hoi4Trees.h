#pragma once
#include "civilisation/CivilisationLayer.h"
#include "climate/Vegetation.h"
#include <array>

namespace Rpx::Hoi4 {
// Continuous canopy is averaged before converting to occupancy. No native mask
// is sampled here: doing so loses sparse stands during downscaling.
inline std::vector<Fwg::Climate::Detail::ForestType>
resampleTrees(std::span<const float> elevation,
              std::span<const Fwg::Climate::Detail::ForestType> types,
              const Arda::Civilization::CivilizationLayer &civilization,
              const Fwg::Climate::ClimateConfig &config,
              const Fwg::Climate::ClimateGenerationContext &context, int width,
              int height) {
  using ForestType = Fwg::Climate::Detail::ForestType;
  using Topography = Arda::Civilization::TopographyType;
  context.validateSize(elevation.size());
  context.validateSize(types.size());
  config.validate();
  if (civilization.tiles.size() > static_cast<size_t>(context.processingArea))
    throw std::invalid_argument("Forest layer does not match map dimensions");
  if (width <= 0 || height <= 0 || width > context.width ||
      height > context.height)
    throw std::invalid_argument("Invalid tree export dimensions");
  std::vector<ForestType> output(static_cast<size_t>(width) * height,
                                 ForestType::NONE);
  if (civilization.effectiveCanopy.empty())
    return output;
  context.validateSize(civilization.effectiveCanopy.size());
  const auto suppressed = [&](int pixel) {
    for (auto type :
         {Topography::CITY, Topography::PORTCITY, Topography::FARMLAND,
          Topography::MINE, Topography::FORESTRY})
      if (civilization.has(pixel, type))
        return true;
    return false;
  };
  std::vector<uint8_t> eligible(context.processingArea);
  for (int y = 0; y < context.height; ++y) {
    for (int x = 0; x < context.width; ++x) {
      const int pixel = y * context.width + x;
      const float canopy = civilization.effectiveCanopy[pixel];
      if (!std::isfinite(canopy) || canopy < 0 || canopy > 1)
        throw std::invalid_argument("Canopy cover must be within [0,1]");
      bool coastal = elevation[pixel] <= 0;
      for (int distance : {-2, -1, 1, 2}) {
        if (x + distance >= 0 && x + distance < context.width)
          coastal |= elevation[y * context.width + x + distance] <= 0;
        if (y + distance >= 0 && y + distance < context.height)
          coastal |= elevation[(y + distance) * context.width + x] <= 0;
      }
      eligible[pixel] =
          !coastal && types[pixel] != ForestType::NONE && !suppressed(pixel);
    }
  }
  const auto thresholds = Fwg::Climate::forestPatchField(config, context, 53);
  const double scaleX = static_cast<double>(context.width) / width;
  const double scaleY = static_cast<double>(context.height) / height;
  for (int y = 0; y < height; ++y) {
    const double top = y * scaleY, bottom = (y + 1) * scaleY;
    for (int x = 0; x < width; ++x) {
      const double left = x * scaleX, right = (x + 1) * scaleX;
      const int center =
          std::min(static_cast<int>((top + bottom) * 0.5), context.height - 1) *
              context.width +
          std::min(static_cast<int>((left + right) * 0.5), context.width - 1);
      if (elevation[center] <= 0 || suppressed(center))
        continue;
      std::array<double, Fwg::Climate::Detail::forestTypeCount> contributions{};
      double total = 0;
      for (int sy = static_cast<int>(top);
           sy < std::min(static_cast<int>(std::ceil(bottom)), context.height);
           ++sy) {
        const double overlapY =
            std::min(bottom, sy + 1.0) - std::max(top, double(sy));
        for (int sx = static_cast<int>(left);
             sx < std::min(static_cast<int>(std::ceil(right)), context.width);
             ++sx) {
          const int pixel = sy * context.width + sx;
          if (!eligible[pixel])
            continue;
          const double overlapX =
              std::min(right, sx + 1.0) - std::max(left, double(sx));
          const double weight =
              overlapX * overlapY * civilization.effectiveCanopy[pixel];
          total += weight;
          contributions.at(static_cast<size_t>(types[pixel])) += weight;
        }
      }
      const float canopy =
          static_cast<float>(std::clamp(total / (scaleX * scaleY), 0.0, 1.0));
      if (!Fwg::Climate::sampleForest(canopy, thresholds[center], config.seed,
                                      x, y))
        continue;
      ForestType selected = ForestType::NONE;
      double best = 0;
      for (size_t type = 0; type < contributions.size(); ++type)
        if (contributions[type] > best) {
          selected = static_cast<ForestType>(type);
          best = contributions[type];
        }
      output[static_cast<size_t>(y) * width + x] = selected;
    }
  }
  return output;
}
} // namespace Rpx::Hoi4
