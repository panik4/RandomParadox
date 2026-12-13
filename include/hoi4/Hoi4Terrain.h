#pragma once
#include "climate/ClimateData.h"
#include "terrain/TerrainData.h"

namespace Rpx::Hoi4::Detail {
// Group FWG landforms into HoI4 relief categories, favoring flatter terrain on
// ties.
inline Fwg::Terrain::LandformId selectRelief(
    const std::array<double, Fwg::Terrain::landformTypeCount> &shares) {
  using L = Fwg::Terrain::LandformId;
  const auto share = [&](L type) { return shares[static_cast<size_t>(type)]; };
  const double plains = share(L::PLAINS) + share(L::VALLEY) +
                        share(L::HIGHLANDS) + 0.5 * share(L::LOWHILLS);
  const double hills = share(L::HILLS) + 0.5 * share(L::LOWHILLS);
  const double mountains = share(L::MOUNTAINS) + share(L::PEAKS);
  if (mountains > plains && mountains > hills)
    return L::MOUNTAINS;
  if (hills > plains)
    return L::HILLS;
  return L::PLAINS;
}
enum class ClimateTerrain { Plains, Jungle, Desert };

inline ClimateTerrain selectClimateTerrain(
    const std::array<double, Fwg::Climate::Detail::climateTypeAmount> &shares) {
  using C = Fwg::Climate::Detail::ClimateClassId;
  const auto share = [&](C type) { return shares[static_cast<size_t>(type)]; };
  const double semiarid = share(C::HOTSEMIARID) + share(C::COLDSEMIARID);
  const double jungle = share(C::TROPICSRAINFOREST) + share(C::TROPICSMONSOON);
  const double desert =
      share(C::DESERT) + share(C::COLDDESERT) + 0.5 * semiarid;
  const double plains = share(C::TROPICSSAVANNA) + share(C::TEMPERATEHOT) +
                        share(C::TEMPERATEWARM) + share(C::TEMPERATECOLD) +
                        share(C::CONTINENTALHOT) + share(C::CONTINENTALWARM) +
                        share(C::CONTINENTALCOLD) + share(C::POLARTUNDRA) +
                        share(C::POLARARCTIC) + share(C::SNOW) + 0.5 * semiarid;
  if (plains >= jungle && plains >= desert)
    return ClimateTerrain::Plains;
  return jungle >= desert ? ClimateTerrain::Jungle : ClimateTerrain::Desert;
}

// The forest source remains the editable civilisation layer.
inline const char *selectVegetationTerrain(ClimateTerrain climate,
                                           bool majorityForest) {
  if (majorityForest)
    return climate == ClimateTerrain::Jungle ? "jungle" : "forest";
  return climate == ClimateTerrain::Desert ? "desert" : "plains";
}
} // namespace Rpx::Hoi4::Detail