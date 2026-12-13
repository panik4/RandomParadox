#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace Rpx::Hoi4 {
// Export-only ceilings. Distances use eight neighbours and wrap horizontally.
inline std::vector<unsigned char>
coastalHeightCeilings(const std::vector<float> &heights, int width, int height,
                      int seaLevel) {
  if (width <= 0 || height <= 0 ||
      std::uint64_t(width) * height != heights.size() || seaLevel < 0 ||
      seaLevel > 254)
    throw std::invalid_argument("Invalid HOI4 coastal export geometry");
  std::vector<unsigned char> distance(heights.size(), 5);
  std::vector<std::size_t> pending;
  for (std::size_t i = 0; i < heights.size(); ++i) {
    if (!std::isfinite(heights[i]) || heights[i] < 0 || heights[i] > 255)
      throw std::invalid_argument("Invalid HOI4 export height");
    if (heights[i] > seaLevel) {
      distance[i] = 0;
      pending.push_back(i);
    }
  }
  for (std::size_t next = 0; next < pending.size(); ++next) {
    const auto i = pending[next];
    if (distance[i] >= 4)
      continue;
    const int x = int(i % width), y = int(i / width);
    for (int dy = -1; dy <= 1; ++dy) {
      if (y + dy < 0 || y + dy >= height)
        continue;
      for (int dx = -1; dx <= 1; ++dx) {
        const auto neighbor =
            std::size_t(y + dy) * width + (x + dx + width) % width;
        if (distance[neighbor] > distance[i] + 1) {
          distance[neighbor] = distance[i] + 1;
          pending.push_back(neighbor);
        }
      }
    }
  }
  for (std::size_t i = 0; i < heights.size(); ++i)
    distance[i] =
        heights[i] > seaLevel
            ? 255
            : static_cast<unsigned char>(std::max(0, seaLevel - distance[i]));
  return distance;
}
} // namespace Rpx::Hoi4
