#pragma once
#include "areas/SuperRegion.h"
#include "hoi4/Hoi4DataStructures.h"
#include <string>

namespace Rpx::Hoi4 {
struct NavalOperationsScripts {
  std::string effects, strategies, metadata;
};
// Physical adjacency only. Diplomatic ownership is resolved by generated
// scripts.
NavalOperationsScripts generateNavalOperationsScripts(
    const Hoi4Data &data,
    const std::vector<std::shared_ptr<Arda::SuperRegion>> &regions);
} // namespace Rpx::Hoi4
