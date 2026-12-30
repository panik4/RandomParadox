#pragma once
#include "utils/FwgGenerationState.h"

namespace Rpx::Hoi4 {
enum ScenarioUpdate : unsigned {
  UpdateIndustry = 1u << 0,
  UpdateResources = 1u << 1,
  UpdateTechnology = 1u << 2,
  UpdateArmy = 1u << 3,
  UpdateNavy = 1u << 4,
  UpdateAir = 1u << 5,
  UpdateFactions = 1u << 6,
  UpdateMilitary = UpdateArmy | UpdateNavy | UpdateAir
};

struct Hoi4GenerationState {
  Fwg::Availability economy = Fwg::Availability::Unavailable;
  Fwg::Availability resources = Fwg::Availability::Unavailable;
  Fwg::Availability countries = Fwg::Availability::Unavailable;
  unsigned optionalUpdates = 0;
  bool prepared = false;
  bool militaryGenerated = false;
  bool factionsAuthored = false;
  template <class Archive> void serialize(Archive &ar, unsigned int) {
    ar & economy & resources & countries & optionalUpdates & prepared &
        militaryGenerated & factionsAuthored;
  }
};
} // namespace Rpx::Hoi4
