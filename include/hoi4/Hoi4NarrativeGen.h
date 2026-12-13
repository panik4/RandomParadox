#pragma once
#include "hoi4/Hoi4DataStructures.h"
#include "hoi4/Hoi4NarrativeText.h"

namespace Rpx::Hoi4 {
struct NarrativeScripts {
  std::string effects, hooks, events, localisation;
};
NarrativeScripts generateNarrativeScripts(const Hoi4Data &data,
                                          const CityReportCatalogue &catalogue);
} // namespace Rpx::Hoi4
