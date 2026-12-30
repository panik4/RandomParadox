#pragma once
#include "FastWorldGenerator.h"
#include "areas/SuperRegion.h"
#include "countries/Country.h"
#include "generic/ModGenerator.h"
#include "generic/StrategicRegion.h"
#include "hoi4/Hoi4Army.h"
#include "hoi4/Hoi4Country.h"
#include "hoi4/Hoi4DecisionGen.h"
#include "hoi4/Hoi4Region.h"
#include "utils/RpxUtils.h"
#include <array>
#include <set>

namespace Rpx::Hoi4 {
struct Hoi4ExportOptions {
  bool generatedCountries = true;
  bool customAiAndNationalSystems = true;
  bool customDecisions = true;
  bool focusTreesEventsAndDiplomacy = true;
  template <class Archive> void serialize(Archive &ar, unsigned int) {
    ar & generatedCountries & customAiAndNationalSystems & customDecisions &
        focusTreesEventsAndDiplomacy;
  }
};

struct Hoi4Config {
  // modifiers for prevalence of certain weather types
  std::map<std::string, double> weatherChances;
  // container holding the resource configurations
  std::map<std::string, std::vector<double>> resources;
  using CTI = Fwg::Climate::Detail::ClimateClassId;
  // Raw 1936 state deposits from tools/hoi4_starting_totals.py.
  std::vector<Arda::Utils::ResConfig> resConfigs{
      {"chromium", true, 1345.0, true, Arda::Utils::rareNoise},
      {"steel", true, 2596.0, true, Arda::Utils::defaultNoise},
      {"tungsten", true, 1346.0, true, Arda::Utils::semiRareNoise},
      {"aluminium", true, 1204.0, true, Arda::Utils::semiRareNoise},
      {"oil", true, 1210.0, true, Arda::Utils::rareLargePatch},
      {"coal", true, 1466.0, true, Arda::Utils::defaultNoise},
      {"rubber",
       true,
       1032.0,
       false,
       Arda::Utils::agriNoise,
       true,
       {{CTI::TROPICSMONSOON, 1.0f},
        {CTI::TROPICSRAINFOREST, 0.8f},
        {CTI::TROPICSSAVANNA, 0.5f}}}};
  float startingArmyStrengthFactor = 1.0f;
  float startingNavyStrengthFactor = 1.0f;
  float startingAirforceStrengthFactor = 1.0f;
  int researchSlotOverride = -1;
  Hoi4ExportOptions exportOptions;
};

struct SupplyHub {
  int provinceID;
  int pixel;
  template <class Archive> void serialize(Archive &ar, unsigned int) {
    ar & provinceID & pixel;
  }
};

struct UnitStackRecord {
  int provinceID, typeIndex;
  double x, y, z, rotation, offset;
  template <class Archive> void serialize(Archive &ar, const unsigned int) {
    ar & provinceID & typeIndex & x & y & z & rotation & offset;
  }
};
struct Hoi4Data {
  std::vector<UnitStackRecord> unitStacks;
  std::vector<std::shared_ptr<Hoi4Country>> bookmarkCountries;
  // containers
  std::vector<std::shared_ptr<Region>> hoi4States;
  std::vector<std::shared_ptr<Hoi4Country>> hoi4Countries;
  // a list of connections: {sourceHub, destHub, provinces the rails go through}
  std::vector<std::vector<int>> supplyNodeConnections;
  std::vector<SupplyHub>
      supplyHubs; // Derived together with railway connections.
  std::vector<std::shared_ptr<Faction>> factions;
  DecisionData decisionData;
  std::map<Arda::Utils::Ideology,
           std::vector<std::shared_ptr<Rpx::Hoi4::Hoi4Country>>>
      greatPowerIdeologyMap;

  Hoi4Data forExport(const Hoi4ExportOptions &options) const {
    auto result = *this;
    if (!options.generatedCountries) {
      result.hoi4Countries.clear();
      result.bookmarkCountries.clear();
      result.factions.clear();
      result.greatPowerIdeologyMap.clear();
    }
    return result;
  }
};

struct Hoi4Stats {
  // vars - track industry statistics
  int totalWorldIndustry = 0;
  int militaryIndustry = 0;
  int navalIndustry = 0;
  int civilianIndustry = 0;

  std::map<Rpx::Hoi4::DivisionType, int> divisionsByType = {
      {Rpx::Hoi4::DivisionType::Irregulars, 0},
      {Rpx::Hoi4::DivisionType::Militia, 0},
      {Rpx::Hoi4::DivisionType::Infantry, 0},
      {Rpx::Hoi4::DivisionType::SupportedInfantry, 0},
      {Rpx::Hoi4::DivisionType::HeavyArtilleryInfantry, 0},
      {Rpx::Hoi4::DivisionType::Cavalry, 0},
      {Rpx::Hoi4::DivisionType::Motorized, 0},
      {Rpx::Hoi4::DivisionType::SupportedMotorized, 0},
      {Rpx::Hoi4::DivisionType::HeavyArtilleryMotorized, 0},
      {Rpx::Hoi4::DivisionType::Armor, 0}};

  void resetDivisionStats() {
    for (auto &[divisionType, count] : divisionsByType) {
      count = 0;
    }
  }

  std::map<Rpx::Hoi4::ShipClassType, int> shipsByClass = {
      {Rpx::Hoi4::ShipClassType::Destroyer, 0},
      {Rpx::Hoi4::ShipClassType::LightCruiser, 0},
      {Rpx::Hoi4::ShipClassType::HeavyCruiser, 0},
      {Rpx::Hoi4::ShipClassType::BattleCruiser, 0},
      {Rpx::Hoi4::ShipClassType::BattleShip, 0},
      {Rpx::Hoi4::ShipClassType::Carrier, 0},
      {Rpx::Hoi4::ShipClassType::Submarine, 0}};

  void resetShipStats() {
    for (auto &[shipClass, count] : shipsByClass) {
      count = 0;
    }
  }

  int totalFighters = 0;
  int totalCAS = 0;
  int totalMediumPlanes = 0;
  int totalHeavyPlanes = 0;
};
} // namespace Rpx::Hoi4
