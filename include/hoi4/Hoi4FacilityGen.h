#pragma once
#include "hoi4/Hoi4DataStructures.h"

namespace Rpx::Hoi4 {
struct FacilityGrant {
  std::string country, type;
  int state, province;
};
struct FacilityScripts {
  std::string effects;
  std::vector<FacilityGrant> grants;
};
// Select sites from already resolved map placements. No persistent model fields
// or snapshot migration are needed; grants are guarded at native startup.
FacilityScripts generateFacilityScripts(const Hoi4Data &data,
                                        bool includeStartingGrants = true);
} // namespace Rpx::Hoi4
