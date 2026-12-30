#include "hoi4/Hoi4Generator.h"
#include "areas/SuperRegion.h"
#include "civilisation/Topography.h"
#include "generic/StrategicRegion.h"
#include "hoi4/Hoi4Companies.h"
#include "hoi4/Hoi4ExportResources.h"
#include "hoi4/Hoi4FacilityGen.h"
#include "hoi4/Hoi4FactionGen.h"
#include "hoi4/Hoi4NarrativeGen.h"
#include "hoi4/Hoi4PrerequisiteChecker.h"
#include "hoi4/Hoi4Terrain.h"
#include "rendering/ArdaVisualisation.h"
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <unordered_set>
using namespace Fwg;
using namespace Fwg::Gfx;
namespace Rpx::Hoi4 {
namespace Detail {
int researchSlotCount(double technologyLevel, double rankModifier) {
  const double count = 3.0 + 2.0 * technologyLevel + rankModifier;
  if (!std::isfinite(count) || count < 0.0)
    throw std::invalid_argument("Invalid research slot count");
  const double rounded = std::round(count);
  if (rounded > std::numeric_limits<int>::max())
    throw std::overflow_error(
        "Research slot count exceeds the signed integer range");
  return static_cast<int>(rounded);
}
} // namespace Detail

namespace {
// Persist the simulation inputs used by HOI4 territory and politics projection.
template <class Archive, class Map, class Fields>
void archiveSimulationMap(Archive &ar, Map &map, Fields fields) {
  std::size_t count = map.size();
  ar & count;
  if constexpr (Archive::is_loading::value) {
    map.clear();
    for (std::size_t i = 0; i < count; ++i) {
      typename Map::key_type id{};
      ar & id;
      fields(map[id]);
    }
  } else {
    for (auto &[key, value] : map) {
      auto id = key;
      ar & id;
      fields(value);
    }
  }
}

template <class Archive>
void archiveScenarioSimulation(Archive &ar,
                               Arda::Simulation::SimulationExport &data) {
  ar & data.year;
  archiveSimulationMap(ar, data.provinces, [&](auto &province) {
    ar & province.id & province.regionId & province.polityId &
        province.cultureId & province.religionId & province.population &
        province.normalizedPopulation & province.development &
        province.normalizedDevelopment & province.overseas & province.colony;
  });
  archiveSimulationMap(ar, data.polities, [&](auto &entry) {
    auto &polity = entry.polity;
    ar & polity.id & polity.colour & polity.governmentForm & polity.stability &
        polity.politicalPower & polity.militaryInfluence & polity.partyControl &
        entry.provinceIds & entry.regionIds;
  });
  auto territory = [&](auto &entry) {
    ar & entry.provinceIds & entry.regionIds;
  };
  archiveSimulationMap(ar, data.historicalPolityPeaks, territory);
  archiveSimulationMap(ar, data.cores, territory);
  archiveSimulationMap(ar, data.claims, territory);
  archiveSimulationMap(ar, data.formables, [&](auto &entry) {
    ar & entry.historicalPolityId & entry.requiredProvinceIds &
        entry.requiredRegionIds & entry.currentOwnerId &
        entry.candidateOwnerIds;
  });
  std::size_t claims = data.claimRecords.size();
  ar & claims;
  if constexpr (Archive::is_loading::value)
    data.claimRecords.resize(claims);
  for (auto &claim : data.claimRecords)
    ar & claim.polityId & claim.regionId & claim.source;
}
} // namespace

Generator::Generator(const std::string &configSubFolder,
                     const boost::property_tree::ptree &rpdConf)
    : Rpx::ModGenerator(configSubFolder, GameType::Hoi4, "hoi4.exe") {
  configureModGen(configSubFolder, Fwg::Cfg::Values().username, rpdConf);
  factories.regionFactory = []() {
    return std::make_shared<Rpx::Hoi4::Region>();
  };

  ardaFactories.countryFactory =
      []() -> std::shared_ptr<Rpx::Hoi4::Hoi4Country> {
    return std::make_shared<Rpx::Hoi4::Hoi4Country>();
  };
}

Generator::~Generator() {}

bool Generator::createPaths() {
  // prepare folder structure
  try {
    // generic cleanup and path creation
    using namespace std::filesystem;
    // GenericModule::createPaths(pathcfg.gameModPath);
    create_directory(pathcfg.gameModPath);
    // map
    remove_all(pathcfg.gameModPath + "/map/");
    remove_all(pathcfg.gameModPath + "/gfx");
    remove_all(pathcfg.gameModPath + "/interface");
    remove_all(pathcfg.gameModPath + "/events/");
    remove_all(pathcfg.gameModPath + "/history");
    remove_all(pathcfg.gameModPath + "/common/");
    remove_all(pathcfg.gameModPath + "/portraits/");
    remove_all(pathcfg.gameModPath + "/localisation/");
    create_directory(pathcfg.gameModPath + "/map/");
    create_directory(pathcfg.gameModPath + "/map/terrain/");
    // gfx
    create_directory(pathcfg.gameModPath + "/gfx/");
    create_directory(pathcfg.gameModPath + "/gfx/flags/");
    // history
    create_directory(pathcfg.gameModPath + "/history/");
    // localisation
    create_directory(pathcfg.gameModPath + "/localisation/");
    // portraits
    create_directory(pathcfg.gameModPath + "/portraits/");
    // common
    create_directory(pathcfg.gameModPath + "/common/");
    // map
    create_directory(pathcfg.gameModPath + "/map/strategicregions/");
    // gfx
    create_directory(pathcfg.gameModPath + "/gfx/flags/small/");
    create_directory(pathcfg.gameModPath + "/gfx/flags/medium/");
    // history
    create_directory(pathcfg.gameModPath + "/history/units/");
    create_directory(pathcfg.gameModPath + "/history/states/");
    create_directory(pathcfg.gameModPath + "/history/countries/");
    // localisation
    create_directory(pathcfg.gameModPath + "/localisation/braz_por/");
    create_directory(pathcfg.gameModPath + "/localisation/english/");
    create_directory(pathcfg.gameModPath + "/localisation/french/");
    create_directory(pathcfg.gameModPath + "/localisation/german/");
    create_directory(pathcfg.gameModPath + "/localisation/japanese/");
    create_directory(pathcfg.gameModPath + "/localisation/korean/");
    create_directory(pathcfg.gameModPath + "/localisation/polish/");
    create_directory(pathcfg.gameModPath + "/localisation/russian/");
    create_directory(pathcfg.gameModPath + "/localisation/simp_chinese/");
    create_directory(pathcfg.gameModPath + "/localisation/spanish/");
    // common
    // create_directory(pathcfg.gameModPath + "/common/national_focus/");
    create_directory(pathcfg.gameModPath + "/common/countries/");
    create_directory(pathcfg.gameModPath + "/common/characters/");
    create_directory(pathcfg.gameModPath + "/common/decisions/");
    create_directory(pathcfg.gameModPath + "/common/ideas/");
    create_directory(pathcfg.gameModPath + "/common/bookmarks/");
    create_directory(pathcfg.gameModPath + "/common/national_focus/");
    create_directory(pathcfg.gameModPath + "/common/country_tags/");
    create_directory(pathcfg.gameModPath + "/common/names/");
    create_directory(pathcfg.gameModPath + "/common/scripted_triggers/");
    create_directory(pathcfg.gameModPath + "/tutorial/");
    return true;
  } catch (std::exception &e) {
    std::string error =
        "Configured paths seem to be messed up, check Hoi4Module.json\n";
    error += "You can try fixing it yourself. Error is:\n ";
    error += e.what();
    Fwg::Utils::Logging::logLine(error);
    throw(std::runtime_error(error.c_str()));
    return false;
  }
}

void Generator::configureModGen(const std::string &configSubFolder,
                                const std::string &username,
                                const boost::property_tree::ptree &rpdConf) {
  Fwg::Utils::Logging::logLine("Reading Hoi4 Config");
  Rpx::Utils::configurePaths(username, "Hearts of Iron IV", rpdConf,
                             this->pathcfg);

  auto &config = Cfg::Values();
  namespace pt = boost::property_tree;
  pt::ptree hoi4Conf;
  try {
    // Read the basic settings
    std::ifstream f(configSubFolder + "/Hearts of Iron IVModule.json");
    std::stringstream buffer;
    if (!f.good())
      Fwg::Utils::Logging::logLine("Config could not be loaded");
    buffer << f.rdbuf();
    Fwg::Parsing::replaceInStringStream(buffer, "//", "/");

    pt::read_json(buffer, hoi4Conf);
  } catch (std::exception &e) {
    Fwg::Utils::Logging::logLine("Incorrect config \"RandomParadox.json\"");
    Fwg::Utils::Logging::logLine("You can try fixing it yourself. Error is: ",
                                 e.what());
    Fwg::Utils::Logging::logLine(
        "Otherwise try running it through a json validator");
    system("pause");
  }
  // Raw 1936 state deposits from tools/hoi4_starting_totals.py.
  this->modConfig.resources = {
      {"aluminium",
       {hoi4Conf.get<double>("hoi4.aluminiumFactor"), 1204.0, 0.3}},
      {"coal", {hoi4Conf.get<double>("hoi4.coalFactor"), 1466.0, 0.2}},
      {"chromium", {hoi4Conf.get<double>("hoi4.chromiumFactor"), 1345.0, 0.2}},
      {"oil", {hoi4Conf.get<double>("hoi4.oilFactor"), 1210.0, 0.1}},
      {"rubber", {hoi4Conf.get<double>("hoi4.rubberFactor"), 1032.0, 0.1}},
      {"steel", {hoi4Conf.get<double>("hoi4.steelFactor"), 2596.0, 0.5}},
      {"tungsten", {hoi4Conf.get<double>("hoi4.tungstenFactor"), 1346.0, 0.2}}};
  this->modConfig.weatherChances = {
      {"baseLightRainChance", hoi4Conf.get<double>("hoi4.baseLightRainChance")},
      {"baseHeavyRainChance", hoi4Conf.get<double>("hoi4.baseHeavyRainChance")},
      {"baseMudChance", hoi4Conf.get<double>("hoi4.baseMudChance")},
      {"baseBlizzardChance", hoi4Conf.get<double>("hoi4.baseBlizzardChance")},
      {"baseSandstormChance", hoi4Conf.get<double>("hoi4.baseSandstormChance")},
      {"baseSnowChance", hoi4Conf.get<double>("hoi4.baseSnowChance")}};
  this->ardaConfig.worldPopulationFactor =
      hoi4Conf.get<double>("scenario.worldPopulationFactor");
  this->ardaConfig.worldIndustryFactor =
      hoi4Conf.get<double>("scenario.industryFactor");
  this->ardaConfig.resourceFactor = hoi4Conf.get<float>("hoi4.resourceFactor");

  // settings for scenGen

  //  passed to generic Scenariohoi4Gen
  this->ardaConfig.numCountries = hoi4Conf.get<int>("scenario.numCountries");
  auto &exports = modConfig.exportOptions;
  exports.generatedCountries = hoi4Conf.get("export.generatedCountries", true);
  exports.customAiAndNationalSystems =
      hoi4Conf.get("export.customAiAndNationalSystems", true);
  exports.customDecisions = hoi4Conf.get("export.customDecisions", true);
  exports.focusTreesEventsAndDiplomacy =
      hoi4Conf.get("export.focusTreesEventsAndDiplomacy", true);
  // force defaults for the game, if not set otherwise
  if (config.areaConfig.regions.targetLandAmount == 0 &&
      config.areaConfig.regions.autoLandParameters)
    config.areaConfig.regions.targetLandAmount = 800;
  // force defaults for the game, if not set otherwise
  if (config.areaConfig.regions.targetSeaAmount == 0 &&
      config.areaConfig.regions.autoSeaParameters)
    config.areaConfig.regions.targetSeaAmount = 160;
  config.resolutionConstraints.forceResolutionBase = true;
  config.resolutionConstraints.resolutionBase = 256;
  config.resolutionConstraints.maxImageArea = 10240 * 1280;
  config.areaConfig.provinces.autoSplit = false;
  config.areaConfig.provinces.rejectWrapOnlyWaterAdjacency = true;
  ardaConfig.locationConfig.miningPerRegion = 0;
  ardaConfig.locationConfig.forestryPerRegion = 0;
  ardaConfig.locationConfig.citiesPerRegion = 2;
  ardaConfig.locationConfig.portsPerRegion = 1;
  ardaConfig.locationConfig.agriculturePerRegion = 3;
  ardaConfig.locationConfig.agricultureFactor = 0.4;
  ardaConfig.locationConfig.urbanFactor = 0.4;
  this->ardaConfig.generationAge = Arda::Utils::GenerationAge::WorldWar;
  ardaConfig.ageConfigs.at(ardaConfig.generationAge).targetWorldPopulation =
      2'077'767'029;
  ardaConfig.calculateTargetWorldPopulation();
  ardaConfig.calculateTargetWorldGdp();
  ardaConfig.targetWorldGdp = 1'000'000'000'000;
  // check if config settings are fine
  config.sanityCheck();
}

void Generator::mapRegions() {
  economyDataChanged();
  invalidateResources();
  bindStateViews();
  applyRegionInput();
}

void Generator::bindStateViews() {
  Fwg::Utils::Logging::logLine("Mapping Regions");
  ardaData.areaData.regions.clear();
  modData.hoi4States.clear();
  stats.militaryIndustry = 0;
  stats.civilianIndustry = 0;
  stats.navalIndustry = 0;
  stats.totalWorldIndustry = 0;
  for (auto &region : this->areaData.regions) {
    std::sort(region->provinces.begin(), region->provinces.end(),
              [](const std::shared_ptr<Fwg::Areas::Province> a,
                 const std::shared_ptr<Fwg::Areas::Province> b) {
                return (*a < *b);
              });
    auto ardaRegion = std::dynamic_pointer_cast<Rpx::Hoi4::Region>(region);
    assert(dynamic_cast<Rpx::Hoi4::Region *>(ardaRegion.get()) != nullptr);
    if (!ardaRegion) {
      Fwg::Utils::Logging::logLine("SEVERE: Bad cast for region ID=",
                                   region->ID);
      continue;
    }
    // generate random name for region

    ardaRegion->identifier = "STATE_" + std::to_string(region->ID + 1);
    ardaRegion->ardaProvinces.clear();
    for (auto &province : ardaRegion->provinces) {
      if (province->ID >= 0 &&
          province->ID < ardaData.areaData.provinces.size() &&
          ardaData.areaData.provinces[province->ID])
        ardaRegion->ardaProvinces.push_back(
            ardaData.areaData.provinces[province->ID]);
      else {
        Fwg::Utils::Logging::logLine("Invalid province ID ", province->ID,
                                     " in region ID ", ardaRegion->ID);
      }
    }
    // save game region to generic module container and to hoi4 specific
    // container
    ardaData.areaData.regions.push_back(ardaRegion);
    modData.hoi4States.push_back(ardaRegion);
  }

  for (size_t i = 0; i < ardaData.areaData.regions.size(); ++i) {
    if (!ardaData.areaData.regions[i]) {
      Fwg::Utils::Logging::logLine("SEVERE: ardaRegions[", i, "] is null!");
      continue;
    }
  }

  // sort by Arda::ArdaProvince ID
  // std::sort(ardaRegions.begin(), ardaRegions.end(),
  //          [](auto l, auto r) { return *l < *r; });
  // check if we have the same amount of ardaProvinces as FastWorldGen provinces
  if (ardaData.areaData.provinces.size() != this->areaData.provinces.size())
    throw(std::runtime_error("Fatal: Lost provinces, terminating"));
  if (ardaData.areaData.regions.size() != this->areaData.regions.size())
    throw(std::runtime_error("Fatal: Lost regions, terminating"));
  for (const auto &ardaRegion : ardaData.areaData.regions) {
    if (ardaRegion->ID > ardaData.areaData.regions.size()) {
      throw(std::runtime_error("Fatal: Invalid region IDs, terminating"));
    }
  }
}

void Generator::mapTerrain() {
  const auto forestMask = Arda::Civilization::forestCoverageMask(
      ardaData.civLayer, Fwg::Cfg::Values().processingArea);
  const auto &config = Fwg::Cfg::Values();
  const auto state = fwgStateSnapshot();
  if (!hasClimateClassificationData(config) || !hasForestsData(config) ||
      state.areaClimateClassification != Fwg::Availability::Available ||
      state.areaForestShares != Fwg::Availability::Available ||
      state.areaLandformShares != Fwg::Availability::Available)
    throw std::runtime_error("Refresh available area climate, forest and "
                             "landform summaries before converting terrain");
  Fwg::Utils::Logging::logLine("Mapping Terrain");
  for (auto &ardaRegion : ardaData.areaData.regions) {
    for (auto &gameProv : ardaRegion->ardaProvinces) {
      gameProv->terrainType = "plains";
      const auto &baseProv = gameProv;
      if (baseProv->isLake()) {
        gameProv->terrainType = "lake";
      } else if (baseProv->isSea()) {
        gameProv->terrainType = "sea";
      } else {
        int marshPixels = this->ardaData.civLayer.countOfTypeInRange(
            baseProv->pixels, Arda::Civilization::TopographyType::MARSH);
        int cityPixels = this->ardaData.civLayer.countOfTypeInRange(
            baseProv->pixels, Arda::Civilization::TopographyType::CITY);

        const auto dominantTerrain =
            Detail::selectRelief(baseProv->landformShares);
        // Relief overrides vegetation and climate when hills or mountains win.
        if (cityPixels > baseProv->pixels.size() / 4) {
          gameProv->terrainType = "urban";
        } else if (dominantTerrain == Fwg::Terrain::LandformId::MOUNTAINS ||
                   dominantTerrain == Fwg::Terrain::LandformId::PEAKS) {
          gameProv->terrainType = "mountain";
        } else if (dominantTerrain == Fwg::Terrain::LandformId::HILLS) {
          gameProv->terrainType = "hills";
        } else if (marshPixels > baseProv->pixels.size() / 2) {
          gameProv->terrainType = "marsh";
        } else {
          const auto climate =
              Detail::selectClimateTerrain(baseProv->climateShares);
          const bool majorityForest =
              Arda::Civilization::countForestPixels(
                  forestMask, baseProv->pixels) > baseProv->pixels.size() * 0.5;
          gameProv->terrainType =
              Detail::selectVegetationTerrain(climate, majorityForest);
        }
      }
    }
  }
}

void Generator::mapCountries() {
  std::unordered_set<const Arda::ArdaRegion *> geography;
  for (const auto &region : ardaData.areaData.regions)
    geography.insert(region.get());
  std::unordered_set<const Region *> currentStates;
  for (const auto &state : modData.hoi4States) {
    if (!state || !geography.contains(state.get()) ||
        !currentStates.insert(state.get()).second)
      throw std::runtime_error("Invalid HOI4 state view");
  }
  std::vector<std::shared_ptr<Hoi4Country>> nextCountries;
  std::vector<std::vector<std::shared_ptr<Region>>> nextStates;
  std::vector<std::unordered_set<const Region *>> nextStateSets;
  std::unordered_set<const Arda::Country *> currentCountries;
  for (const auto &[tag, base] : ardaData.countries) {
    const auto country = std::dynamic_pointer_cast<Hoi4Country>(base);
    if (!country || tag != country->tag)
      throw std::runtime_error("Invalid HOI4 country type or unnormalised tag");
    nextCountries.push_back(country);
    currentCountries.insert(country.get());
    auto &states = nextStates.emplace_back();
    auto &stateSet = nextStateSets.emplace_back();
    for (const auto &baseRegion : country->ownedRegions) {
      auto state = std::dynamic_pointer_cast<Region>(baseRegion);
      if (!state || !currentStates.contains(state.get()) ||
          !stateSet.insert(state.get()).second)
        throw std::runtime_error(
            "HOI4 country references missing or replaced state");
      states.push_back(std::move(state));
    }
  }
  for (const auto &country : nextCountries)
    for (const auto &neighbour : country->neighbourCountries)
      if (!neighbour || !currentCountries.contains(neighbour.get()))
        throw std::runtime_error("HOI4 country references missing neighbour");
  std::unordered_set<const Arda::Country *> previousCountries;
  for (const auto &country : modData.hoi4Countries)
    previousCountries.insert(country.get());
  bool changed = modData.hoi4Countries.size() != nextCountries.size();
  bool replaced = false;
  for (const auto &old : modData.hoi4Countries)
    if (!old || !currentCountries.contains(old.get()))
      replaced = true;
  for (size_t i = 0; i < nextCountries.size(); ++i) {
    const auto &country = nextCountries[i];
    const auto &states = nextStates[i];
    changed |= !previousCountries.contains(country.get());
    if (country->hoi4Regions.size() != states.size())
      changed = true;
    else
      for (const auto &state : country->hoi4Regions)
        if (!nextStateSets[i].contains(state.get()))
          changed = true;
  }
  for (const auto &faction : modData.factions) {
    if (!ardaData.countries.contains(faction->factionLeader))
      replaced = true;
    for (const auto &tag : faction->memberTags)
      if (!ardaData.countries.contains(tag))
        replaced = true;
  }
  if (replaced || (changed && previousCountries.empty()))
    invalidateCountryDetails();
  else if (changed) {
    generationState.optionalUpdates |=
        UpdateTechnology | UpdateMilitary | UpdateFactions;
    generationState.prepared = false;
  }
  if (replaced) {
    modData.factions.clear();
    generationState.factionsAuthored = false;
    modData.greatPowerIdeologyMap.clear();
    for (const auto &country : nextCountries)
      country->faction = nullptr;
  }
  for (size_t i = 0; i < nextCountries.size(); ++i)
    nextCountries[i]->hoi4Regions = std::move(nextStates[i]);
  modData.hoi4Countries = std::move(nextCountries);
}
void Generator::generateStateSpecifics() {
  generateStateEconomy(true, true, true, false);
}

void Generator::regenerateStateEconomy() {
  generateStateEconomy(true, false, false, false);
}

void Generator::generateStateEconomy(bool industry, bool infrastructure,
                                     bool sites, bool preserveAuthored) {
  PrerequisiteChecker::require(
      PrerequisiteChecker::canGenerateStateEconomy(*this),
      "Generate state economy");
  if (infrastructure && !preserveAuthored)
    for (const auto &state : modData.hoi4States)
      state->authoredInfrastructure = 0;
  Rpx::Hoi4::generateStateSpecifics(modData, stats, ardaConfig, areaData,
                                    terrainData, ardaData.areaData.regions,
                                    provinceMap, industry, infrastructure,
                                    sites, preserveAuthored);
  if (industry && infrastructure && sites)
    generationState.economy = Fwg::Availability::Available;
  if (industry)
    generationState.optionalUpdates &= ~UpdateIndustry;
  onStateEconomyEdited((industry ? UpdateMilitary | UpdateFactions : 0u) |
                       (sites ? UpdateNavy | UpdateAir : 0u));
  if (imageProgress && countryMap.size())
    imageProgress(visualiseCountries(countryMap, worldMap), {});
}

void Generator::generateStateResources() {
  PrerequisiteChecker::require(PrerequisiteChecker::canGenerateResources(*this),
                               "Generate state resources");
  Rpx::Hoi4::generateStateResources(modConfig, ardaConfig, areaData,
                                    climateData, shared_from_this());
  for (auto &state : modData.hoi4States)
    state->authoredResources = false;
  gatherStatistics();
  generationState.resources = Fwg::Availability::Available;
  generationState.optionalUpdates &= ~UpdateResources;
  if (imageProgress && countryMap.size())
    imageProgress(visualiseCountries(countryMap, worldMap), {});
}

bool Generator::exportReady() const {
  if (!hasCountriesData())
    return false;
  for (const auto &country : modData.hoi4Countries) {
    if (!country || !ardaData.countries.contains(country->tag))
      return false;
    for (const auto &region : country->ownedRegions) {
      if (std::find(modData.hoi4States.begin(), modData.hoi4States.end(),
                    region) == modData.hoi4States.end() ||
          region->owner != country)
        return false;
    }
    const auto ownsProvince = [&](const auto &province) {
      return province && province->owner == country->tag &&
             std::ranges::find(country->ownedProvinces, province) !=
                 country->ownedProvinces.end();
    };
    for (const auto &division : country->divisions)
      if (!ownsProvince(division.location))
        return false;
    for (const auto &fleet : country->fleets)
      if (!ownsProvince(fleet.startingPort) ||
          std::ranges::none_of(country->hoi4Regions, [&](const auto &state) {
            return state->navalBases.contains(fleet.startingPort->ID);
          }))
        return false;
    for (const auto &base : country->airBases)
      if (!base ||
          std::ranges::none_of(country->hoi4Regions, [&](const auto &state) {
            return state->ID == base->regionID && state->airBase == base;
          }))
        return false;
  }
  std::map<std::string, const Faction *> factionMembership;
  for (const auto &faction : modData.factions) {
    if (!faction || !ardaData.countries.contains(faction->factionLeader) ||
        std::ranges::find(faction->memberTags, faction->factionLeader) ==
            faction->memberTags.end())
      return false;
    for (const auto &tag : faction->memberTags) {
      const auto member = ardaData.countries.find(tag);
      if (member == ardaData.countries.end())
        return false;
      const auto country =
          std::dynamic_pointer_cast<Hoi4Country>(member->second);
      if (!country || country->ownedRegions.empty() ||
          country->faction != faction ||
          !factionMembership.emplace(tag, faction.get()).second)
        return false;
    }
  }
  for (const auto &country : modData.hoi4Countries)
    if (country->faction && !factionMembership.contains(country->tag))
      return false;
  return hasStateEconomyData() && hasStateResourcesData() &&
         hasCountryDetailsData() && hasMilitaryData();
}

void Generator::regenerateStateData() {
  PrerequisiteChecker::require(PrerequisiteChecker::canGenerateStateData(*this),
                               "Generate state data");
  generateStateSpecifics();
  generateStateResources();
}

void Generator::rebuildFactions(bool rebalanceGovernments) {
  PrerequisiteChecker::require(PrerequisiteChecker::canRebuildFactions(*this),
                               "Rebuild factions");
  refreshCountryTerritoryData();
  if (rebalanceGovernments)
    balanceGreatPowers();
  generateAndBalanceFactions();
  generationState.factionsAuthored = false;
  generationState.optionalUpdates &= ~UpdateFactions;
}

std::vector<Faction> Generator::factionDraft() const {
  std::vector<Faction> result;
  for (const auto &faction : modData.factions)
    if (faction)
      result.push_back(*faction);
  return result;
}

void Generator::applyFactionDraft(std::vector<Faction> factions) {
  std::set<std::string> ids;
  std::map<std::string, std::shared_ptr<Faction>> members;
  std::vector<std::shared_ptr<Faction>> next;
  for (const auto &faction : factions)
    if (!faction.faction_template.empty() &&
        !ids.insert(faction.faction_template).second)
      throw std::invalid_argument("Duplicate faction identifier");
  for (auto &faction : factions) {
    if (faction.name.find_first_not_of(" \t\r\n") == std::string::npos ||
        faction.name.find_first_of("\r\n") != std::string::npos ||
        faction.ideology == Arda::Utils::Ideology::NONE ||
        std::ranges::find(faction.memberTags, faction.factionLeader) ==
            faction.memberTags.end())
      throw std::invalid_argument(
          "Each faction needs a name, ideology and leader in its roster");
    if (faction.faction_template.empty()) {
      const auto base = "rpx_generated_faction_" + faction.factionLeader;
      faction.faction_template = base;
      for (int suffix = 2; !ids.insert(faction.faction_template).second;
           ++suffix)
        faction.faction_template = base + "_" + std::to_string(suffix);
    }
    auto stored = std::make_shared<Faction>(std::move(faction));
    for (const auto &tag : stored->memberTags) {
      const auto found = ardaData.countries.find(tag);
      if (found == ardaData.countries.end() || !found->second ||
          found->second->ownedRegions.empty() ||
          !members.emplace(tag, stored).second)
        throw std::invalid_argument(
            "Faction members must be on-map and appear in only one roster");
    }
    next.push_back(std::move(stored));
  }
  for (auto &country : modData.hoi4Countries) {
    const auto member = members.find(country->tag);
    country->faction = member == members.end() ? nullptr : member->second;
  }
  modData.factions = std::move(next);
  generationState.factionsAuthored = true;
  generationState.optionalUpdates &= ~UpdateFactions;
}

void Generator::refreshCountryTerritoryData() {
  refreshCountryTerritories();
  mapCountries();
  stats.totalWorldIndustry = 0;
  evaluateCountryStrength(modData, stats, ardaData);
}

void Generator::regenerateCharactersAndAppearance() {
  PrerequisiteChecker::require(
      PrerequisiteChecker::canGenerateAppearance(*this),
      "Generate appearance and characters");
  Hoi4Data characters;
  characters.hoi4Countries = modData.hoi4Countries;
  for (const auto &country : modData.hoi4Countries) {
    assignAppearance(*country);
    country->detailsInitialized = true;
    country->authoredAppearance = false;
  }
  generateCharacters(characters);
}

void Generator::generateCountryTechnologies() { generateTechLevels(modData); }

void Generator::generateCountryForces() {
  for (auto &region : modData.hoi4States)
    region->airBase = nullptr;
  for (auto &country : modData.hoi4Countries) {
    country->tankVariants.clear();
  }

  generateArmorVariants(modData);
  generateCountryUnits(modConfig, modData, stats);
  generateCountryNavies(modConfig, modData, stats, ardaData.areaData.provinces);
  generateAirVariants(modConfig, modData);
}

void Generator::nameCountries() {
  Arda::ArdaGen::nameCountries();
  for (auto &country : modData.hoi4Countries)
    country->generateNamePools();
  for (auto &country : modData.hoi4Countries) {
    if (!country)
      continue;
    const auto culture = country->getPrimaryCulture();
    if (!culture || !culture->language)
      continue;
    auto &language = *culture->language;

    if (ardaData.nData.ideologyNames.contains(country->ideology))
      country->fullName = NameGeneration::modifyWithIdeology(
          country->ideology, country->name, country->adjective, ardaData.nData);

    for (auto &character : country->characters) {
      const auto category =
          character.gender == Arda::Gender::Male ? "MaleNames" : "FemaleNames";
      character.name =
          language.getRandomCapitalisedWordFromVocabulary(category);
      character.surname =
          language.getRandomCapitalisedWordFromVocabulary("Surnames");
    }

    for (auto &variant : country->tankVariants)
      variant.name = language.generateGenericCapitalizedWord() + " Mk " +
                     std::to_string(RandNum::getRandom(0, 3));
    for (auto &variant : country->planeVariants)
      variant.name = language.generateGenericCapitalizedWord() + " Mk " +
                     std::to_string(RandNum::getRandom(0, 3));

    for (auto &[type, classes] : country->shipClasses) {
      for (auto &shipClass : classes) {
        shipClass.name = language.generateGenericCapitalizedWord() + " Class";
      }
    }
    const auto refreshShipClass = [&](ShipClass &shipClass) {
      const auto classes = country->shipClasses.find(shipClass.type);
      if (classes == country->shipClasses.end())
        return;
      const auto matchingClass =
          std::find_if(classes->second.begin(), classes->second.end(),
                       [&](const auto &candidate) {
                         return candidate.era == shipClass.era;
                       });
      if (matchingClass != classes->second.end())
        shipClass = *matchingClass;
    };
    for (auto &ship : country->ships) {
      if (!ship)
        continue;
      refreshShipClass(ship->shipClass);
      ship->name = language.generateGenericCapitalizedWord();
    }
    const auto refreshAirWing = [&](AirWing &wing, std::size_t index) {
      for (const auto &variant : country->planeVariants) {
        if (wing.variant.bbaFrameName == variant.bbaFrameName) {
          wing.variant = variant;
          break;
        }
      }
      wing.name = std::to_string(index) + ". " + wing.variant.name;
    };
    for (std::size_t index = 0; index < country->airWings.size(); ++index)
      refreshAirWing(country->airWings[index], index);
    for (auto &airBase : country->airBases) {
      if (!airBase)
        continue;
      for (std::size_t index = 0; index < airBase->wings.size(); ++index)
        refreshAirWing(airBase->wings[index], index);
    }
    for (auto &fleet : country->fleets)
      fleet.name = country->name + " Fleet";

    for (auto &divisionTemplate : country->divisionTemplates)
      divisionTemplate.name =
          country->adjective + " " + divisionTypeMap.at(divisionTemplate.type);
    std::map<DivisionType, int> divisionCounts;
    for (auto &division : country->divisions) {
      division.divisionTemplate.name =
          country->adjective + " " +
          divisionTypeMap.at(division.divisionTemplate.type);
      const auto number = ++divisionCounts[division.divisionTemplate.type];
      division.name = Hoi4::ordinal(number);
      if (division.location)
        division.name += " '" + division.location->name + "'";
      division.name += " " + division.divisionTemplate.name;
    }
  }
}

void Generator::updateResearchSlots() {
  for (auto &country : modData.hoi4Countries) {
    if (country->ownedRegions.empty())
      continue;
    // amount of research slots between 3 and 6, depending on average
    // development of the country and strength rank
    auto rankModifier = 0.0;
    if (country->rank == Arda::Rank::RegionalPower) {
      rankModifier = 0.5;
    } else if (country->rank == Arda::Rank::GreatPower) {
      rankModifier = 1.0;
    } else if (country->rank == Arda::Rank::SecondaryPower) {
      rankModifier = 0.75;
    } else if (country->rank == Arda::Rank::LocalPower) {
      rankModifier = 0.25;
    }

    // rounded to the nearest integer
    if (country->researchSlotOverride >= 0)
      country->researchSlots = country->researchSlotOverride;
    else if (!country->hasImportedField(17))
      country->researchSlots =
          modConfig.researchSlotOverride >= 0
              ? modConfig.researchSlotOverride
              : Detail::researchSlotCount(country->technologyLevel,
                                          rankModifier);
  }
}

void Generator::refreshMilitaryInputs() {
  updateResearchSlots();
  for (auto &country : modData.hoi4Countries) {
    if (country->ownedRegions.empty())
      continue;
    // gather all naval bases from all regions
    std::vector<int> navalBases;
    for (auto &region : country->hoi4Regions) {
      for (auto &navBase : region->navalBases) {
        navalBases.push_back(navBase.first);
      }
    }

    const auto coastal = std::count_if(
        country->ownedRegions.begin(), country->ownedRegions.end(),
        [](const auto &region) { return region->isCoastalToOcean(); });
    country->navalFocus =
        navalBases.empty()
            ? 0.0
            : std::min(50.0, 100.0 * coastal / country->ownedRegions.size());
    country->landFocus = 100.0 - country->airFocus - country->navalFocus;
    // check if this country has a navalfocus larger 0, but no port
    if (country->navalFocus > 0 && navalBases.size() == 0) {
      // if we have a naval focus, but no port, we need to reduce the naval
      // focus
      country->landFocus += country->navalFocus;
      country->navalFocus = 0;
    }
  }
}
void Generator::recalculateCountryMilitaryData() {
  PrerequisiteChecker::require(
      PrerequisiteChecker::canRecalculateMilitary(*this),
      "Recalculate country military");
  clearCountryForces();
  for (const auto &country : modData.hoi4Countries) {
    if (!country)
      continue;
    country->importedCountryFields &= ~(1u << 16);
    country->militaryUpdates = 0;
    country->hullTech.clear();
    country->navyTechs.clear();
    country->shipClasses.clear();
    country->infantryTechs.clear();
    country->armorTechs.clear();
    country->airTechs.clear();
    country->industryElectronicTechs.clear();
  }
  refreshCountryTerritoryData();
  refreshMilitaryInputs();
  generateCountryTechnologies();
  generateCountryForces();
  generationState.optionalUpdates &= ~(UpdateTechnology | UpdateMilitary);
  generationState.militaryGenerated = true;
}

void Generator::generateInitialMilitary() {
  PrerequisiteChecker::require(
      PrerequisiteChecker::canRecalculateMilitary(*this),
      "Generate starting military");
  if (hasMilitaryData())
    return;
  refreshCountryTerritoryData();
  refreshMilitaryInputs();
  generateCountryTechnologies();
  generateCountryForces();
  generationState.optionalUpdates &= ~(UpdateTechnology | UpdateMilitary);
  generationState.militaryGenerated = true;
}

void Generator::regenerateCountryForces() {
  regenerateMilitaryBranches(UpdateMilitary);
}

void Generator::regenerateMilitaryBranches(unsigned branches,
                                           const std::string &tag) {
  PrerequisiteChecker::require(PrerequisiteChecker::canRegenerateForces(*this),
                               "Regenerate country forces");
  refreshCountryTerritoryData();
  refreshMilitaryInputs();
  Hoi4Data selected;
  Hoi4Data *target = &modData;
  if (!tag.empty()) {
    const auto found = ardaData.countries.find(tag);
    if (found == ardaData.countries.end() ||
        found->second->ownedRegions.empty())
      throw std::invalid_argument("Select an on-map country");
    selected.hoi4Countries.push_back(
        std::static_pointer_cast<Hoi4Country>(found->second));
    target = &selected;
  }
  if (branches & UpdateArmy) {
    for (auto &country : target->hoi4Countries)
      country->tankVariants.clear();
    generateArmorVariants(*target);
    generateCountryUnits(modConfig, *target, stats);
    if (!tag.empty()) {
      stats.resetDivisionStats();
      for (const auto &country : modData.hoi4Countries)
        for (const auto &division : country->divisions)
          ++stats.divisionsByType[division.divisionTemplate.type];
    }
  }
  if (branches & UpdateNavy) {
    for (auto &country : target->hoi4Countries) {
      country->importedCountryFields &= ~(1u << 16);
      country->convoyAmount = 0;
    }
    generateCountryNavies(modConfig, *target, stats,
                          ardaData.areaData.provinces);
    if (!tag.empty()) {
      stats.resetShipStats();
      for (const auto &country : modData.hoi4Countries)
        for (const auto &ship : country->ships)
          if (ship)
            ++stats.shipsByClass[ship->shipClass.type];
    }
    if (!(branches & UpdateAir)) {
      if (tag.empty())
        generationState.optionalUpdates |= UpdateAir;
      else
        selected.hoi4Countries.front()->militaryUpdates |= UpdateAir;
    }
  }
  if (branches & UpdateAir) {
    for (const auto &country : target->hoi4Countries)
      for (auto &state : country->hoi4Regions)
        state->airBase.reset();
    generateAirVariants(modConfig, *target);
  }
  for (auto &country : target->hoi4Countries)
    country->militaryUpdates &= ~branches;
  if (tag.empty())
    generationState.optionalUpdates &= ~(branches & UpdateMilitary);
}

unsigned Generator::pendingOptionalUpdates() const {
  auto pending = generationState.optionalUpdates;
  if (!hasStateEconomyData())
    pending &= ~UpdateIndustry;
  if (!hasStateResourcesData())
    pending &= ~UpdateResources;
  if (!hasMilitaryData()) {
    pending &= ~(UpdateTechnology | UpdateMilitary);
  } else {
    for (const auto &country : modData.hoi4Countries)
      if (!country->ownedRegions.empty())
        pending |= country->militaryUpdates;
  }
  if (modData.factions.empty() && !generationState.factionsAuthored)
    pending &= ~UpdateFactions;
  return pending;
}

void Generator::recalculateOptionals(unsigned updates) {
  updates &= pendingOptionalUpdates();
  const auto run = [](const char *name, auto operation) {
    try {
      operation();
      Fwg::Utils::Logging::logLine("Recalculated ", name);
    } catch (const std::exception &error) {
      throw std::runtime_error(std::string("Recalculation stopped at ") + name +
                               ": " + error.what());
    }
  };
  if (updates & UpdateIndustry)
    run("industry", [&] { regenerateStateEconomy(); });
  if (updates & UpdateResources)
    run("resources", [&] { generateStateResources(); });
  if (updates & UpdateTechnology)
    run("technologies and forces", [&] { recalculateCountryMilitaryData(); });
  else if (updates & UpdateMilitary) {
    const auto global =
        updates & generationState.optionalUpdates & UpdateMilitary;
    if (global)
      run("forces", [&] { regenerateMilitaryBranches(global); });
    for (const auto &country : modData.hoi4Countries) {
      const auto local = updates & country->militaryUpdates & UpdateMilitary;
      if (local && !country->ownedRegions.empty())
        run(country->tag.c_str(),
            [&] { regenerateMilitaryBranches(local, country->tag); });
    }
  }
  if (updates & UpdateFactions)
    run("factions", [&] { rebuildFactions(); });
}
void Generator::recalculateCountryDetails(bool preserveMilitary) {
  generateHardCountrySpecifics(preserveMilitary);
  if (modData.factions.empty() && !generationState.factionsAuthored &&
      PrerequisiteChecker::canRebuildFactions(*this).ready())
    rebuildFactions();
}
void Generator::generateSoftCountryDetails(bool onlyMissing) {
  PrerequisiteChecker::require(PrerequisiteChecker::canGeneratePolitics(*this),
                               "Generate country politics");
  Fwg::Utils::Logging::logLine("HOI4: Electing Tyrants");
  for (auto &country : modData.hoi4Countries) {
    if (!country->ownedRegions.size())
      continue;
    if (onlyMissing && country->politicsInitialized)
      continue;
    country->politicsInitialized = false;
    if (!onlyMissing) {
      country->importedCountryFields &= ~0xffc0u;
      country->authoredPolitics = false;
    }
    const auto existingParties = country->parties;
    const auto existingIdeology = country->ideology;
    const auto existingElections = country->allowElections;
    const auto existingDate = country->lastElection;
    const auto existingWarSupport = country->warSupport;
    const auto existingStability = country->stability;
    // select a random country ideology
    for (auto &popularity : country->parties) {
      popularity = RandNum::getRandom(1, 100);
    }
    country->normalisePartyPopularities();
    int remaining = 100;
    int missing = 0;
    for (unsigned index = 0; index < country->parties.size(); ++index) {
      if (country->hasImportedField(9 + index)) {
        country->parties[index] = existingParties[index];
        remaining -= existingParties[index];
      } else {
        ++missing;
      }
    }
    if (missing && missing != static_cast<int>(country->parties.size())) {
      if (remaining < 0)
        throw std::invalid_argument("Imported party popularity exceeds 100");
      for (unsigned index = 0; index < country->parties.size(); ++index) {
        if (country->hasImportedField(9 + index))
          continue;
        const auto share = remaining / missing--;
        country->parties[index] = share;
        remaining -= share;
      }
    }

    const auto previousIdeology = country->ideology;
    country->ideology =
        selectPartyIdeology(country->parties, RandNum::getRandom(0, 4) == 0);
    if (country->hasImportedField(7))
      country->ideology = existingIdeology;
    // random stability between 0 and 100
    country->stability = RandNum::getRandom(0, 100);
    // random war support between 0 and 100, higher for fascist and communist
    // countries
    if (country->ideology == Arda::Utils::Ideology::FASCISM ||
        country->ideology == Arda::Utils::Ideology::COMMUNISM) {
      country->warSupport = RandNum::getRandom(40, 80);
    } else {
      country->warSupport = RandNum::getRandom(20, 60);
    }

    const auto authoredName = country->fullName;
    const bool preserveName =
        onlyMissing &&
        (country->detailsInitialized || country->hasImportedField(6)) &&
        !authoredName.empty();
    applyPoliticalDetails(*country, previousIdeology, ardaData.nData);
    if (preserveName)
      country->fullName = authoredName;
    if (country->hasImportedField(8))
      country->allowElections = existingElections;
    if (country->hasImportedField(13))
      country->lastElection = existingDate;
    if (country->hasImportedField(14))
      country->warSupport = existingWarSupport;
    if (country->hasImportedField(15))
      country->stability = existingStability;
    country->politicsInitialized = true;
  }
  if (!onlyMissing)
    generationState.optionalUpdates |= UpdateFactions;
  // now that politics are settled, AND hard data has been generated, we can
  // balance the great powers and factions
}

void Generator::generateHardCountrySpecifics(bool preserveMilitary) {
  PrerequisiteChecker::require(
      PrerequisiteChecker::canGenerateCountryDetails(*this),
      "Generate country details");
  if (!preserveMilitary)
    invalidateCountryMechanics();
  refreshCountryTerritoryData();
  Fwg::Utils::Logging::logLine("HOI4: Choosing uniforms");

  Fwg::Utils::Randomisation::resetRandomisation();
  for (auto &country : modData.hoi4Countries) {
    if (!country->ownedRegions.size())
      continue;
    // refresh the provinces
    country->evaluateProvinces();
    if (!country->detailsInitialized || country->gfxCulture.empty()) {
      assignAppearance(*country);
    }
  }
  generateInitialMilitary();
  Hoi4Data newlyCreated;
  for (const auto &country : modData.hoi4Countries)
    if (country->characters.empty() && !country->ownedRegions.empty())
      newlyCreated.hoi4Countries.push_back(country);
  generateCharacters(newlyCreated);
  generateSoftCountryDetails(true);
  for (const auto &country : modData.hoi4Countries) {
    if (!country->detailsInitialized && country->fullName.empty() &&
        ardaData.nData.ideologyNames.contains(country->ideology))
      country->fullName = NameGeneration::modifyWithIdeology(
          country->ideology, country->name, country->adjective, ardaData.nData);
    country->detailsInitialized = true;
  }
  for (auto &country : modData.hoi4Countries)
    country->generateNamePools();
  const auto companyCatalogue = loadCompanyCatalogue(
      Fwg::Cfg::Values().resourcePath + "hoi4/companies/catalogue.json");
  for (auto &country : modData.hoi4Countries)
    if (!country->ownedRegions.empty())
      assignCompanies(*country, companyCatalogue,
                      static_cast<uint64_t>(RandNum::seed()));
  distributeVictoryPoints(modData, ardaData.areaData.provinces);
  generationState.countries = Fwg::Availability::Available;
  if (imageProgress && countryMap.size())
    imageProgress(visualiseCountries(countryMap, worldMap), {});
}

void Generator::deriveCountrySpecificsFromSimulation() {
  PrerequisiteChecker::require(
      PrerequisiteChecker::canGenerateCountryDetails(*this),
      "Derive country details");
  refreshCountryTerritoryData();
  applySimulationPolitics();
  generateHardCountrySpecifics();
  rebuildFactions();
}

Fwg::PrerequisiteResult Generator::countryDerivationPrerequisites() const {
  return PrerequisiteChecker::canDeriveCountriesFromSimulation(*this);
}
void Generator::deriveCountriesFromSimulation() {
  PrerequisiteChecker::require(
      PrerequisiteChecker::canDeriveCountriesFromSimulation(*this),
      "Derive HOI4 countries");
  Arda::ArdaGen::deriveCountriesFromSimulation();
  deriveCountrySpecificsFromSimulation();
}

void Generator::applySimulationPolitics(bool onlyMissing) {
  PrerequisiteChecker::require(
      PrerequisiteChecker::canApplySimulationPolitics(*this),
      "Apply simulation politics");
  for (auto &country : modData.hoi4Countries) {
    if (onlyMissing && (country->politicsInitialized ||
                        (country->importedCountryFields & 0xff80u)))
      continue;
    if (country->ownedRegions.empty())
      continue;

    const auto polity =
        ardaData.simulationExport.polities.find(country->polityID);
    if (polity == ardaData.simulationExport.polities.end())
      continue;

    const auto fullName = country->fullName;
    if (!onlyMissing) {
      country->importedCountryFields &= ~0xffc0u;
      country->authoredPolitics = false;
    }
    const auto &simulationPolity = polity->second.polity;
    setSimulationParties(*country, polity->second);
    const auto previousIdeology = country->ideology;
    country->ideology = ideologyFromGovernment(simulationPolity.governmentForm);
    country->stability = static_cast<int>(
        std::lround(std::clamp(simulationPolity.stability, 0.0, 1.0) * 100.0));
    country->warSupport = static_cast<int>(std::lround(
        std::clamp(3.0 * simulationPolity.militaryInfluence, 0.0, 1.0) *
        100.0));
    applyPoliticalDetails(*country, previousIdeology, ardaData.nData);
    if (onlyMissing &&
        (country->detailsInitialized || country->hasImportedField(6)) &&
        !fullName.empty())
      country->fullName = fullName;
    country->politicsInitialized = true;
  }
  if (!onlyMissing)
    generationState.optionalUpdates |= UpdateFactions;
}

void Generator::balanceGreatPowers() {
  Fwg::Utils::Logging::logLine("HOI4: Balancing ideology strength");
  using Arda::Utils::Ideology;
  std::map<Ideology, double> strength = {{Ideology::FASCISM, 0.0},
                                         {Ideology::DEMOCRATIC, 0.0},
                                         {Ideology::COMMUNISM, 0.0},
                                         {Ideology::NEUTRALITY, 0.0}};
  std::map<Ideology, size_t> counts;
  std::vector<std::shared_ptr<Hoi4Country>> countries;
  double totalStrength = 0.0;
  for (const auto &country : modData.hoi4Countries) {
    if (country->ownedRegions.empty() || !strength.contains(country->ideology))
      continue;
    countries.push_back(country);
    strength.at(country->ideology) += country->importanceScore;
    totalStrength += country->importanceScore;
    ++counts[country->ideology];
  }
  std::sort(countries.begin(), countries.end(),
            [](const auto &a, const auto &b) { return a->tag < b->tag; });
  // Normalize scores so the improvement tolerance is independent of world size.
  const double scale = totalStrength > 0.0 ? totalStrength : 1.0;
  for (auto &[ideology, score] : strength)
    score /= scale;

  std::unordered_set<const Hoi4Country *> changed;
  auto moveCountry = [&](const std::shared_ptr<Hoi4Country> &country,
                         Ideology target) {
    const auto source = country->ideology;
    const double score = country->importanceScore / scale;
    strength.at(source) -= score;
    strength.at(target) += score;
    --counts[source];
    ++counts[target];
    country->ideology = target;
    applyPoliticalDetails(*country, source, ardaData.nData);
    changed.insert(country.get());
  };
  // Reduction in the sum of squared ideology strengths. With fixed total
  // strength, minimizing this also minimizes variance around an equal share.
  auto improvement = [&](const Hoi4Country &country, Ideology target) {
    const double score = country.importanceScore / scale;
    return 2.0 * score *
           (strength.at(country.ideology) - strength.at(target) - score);
  };

  // Cover missing ideologies first, without taking a sole representative.
  for (const auto &[target, score] : strength) {
    if (counts[target] != 0)
      continue;
    std::shared_ptr<Hoi4Country> best;
    double bestImprovement = -std::numeric_limits<double>::infinity();
    for (const auto &country : countries) {
      if (counts[country->ideology] <= 1 || changed.contains(country.get()))
        continue;
      const double gain = improvement(*country, target);
      if (gain > bestImprovement) {
        best = country;
        bestImprovement = gain;
      }
    }
    if (best)
      moveCountry(best, target);
  }

  // Keep political changes limited: at most four per rebuild, including
  // coverage repairs, and never flip the same country twice.
  while (changed.size() < 4) {
    std::shared_ptr<Hoi4Country> best;
    auto bestTarget = Ideology::NEUTRALITY;
    double bestImprovement = 1e-9;
    for (const auto &country : countries) {
      if (counts[country->ideology] <= 1 || changed.contains(country.get()))
        continue;
      for (const auto &[target, score] : strength) {
        if (target == country->ideology)
          continue;
        const double gain = improvement(*country, target);
        if (gain > bestImprovement) {
          best = country;
          bestTarget = target;
          bestImprovement = gain;
        }
      }
    }
    if (!best)
      break;
    moveCountry(best, bestTarget);
  }
}

void Generator::generateAndBalanceFactions() {
  modData.factions.clear();
  for (auto &country : modData.hoi4Countries)
    country->faction = nullptr;
  Fwg::Utils::Logging::logLine("HOI4: Balancing factions");

  modData.greatPowerIdeologyMap = {{Arda::Utils::Ideology::FASCISM, {}},
                                   {Arda::Utils::Ideology::DEMOCRATIC, {}},
                                   {Arda::Utils::Ideology::COMMUNISM, {}},
                                   {Arda::Utils::Ideology::NEUTRALITY, {}}};
  std::map<Arda::Utils::Ideology, std::shared_ptr<Hoi4Country>> leaders;
  for (const auto &country : modData.hoi4Countries) {
    if (country->ownedRegions.empty() ||
        !modData.greatPowerIdeologyMap.contains(country->ideology))
      continue;
    if (country->rank == Arda::Rank::GreatPower)
      modData.greatPowerIdeologyMap.at(country->ideology).push_back(country);
    auto &leader = leaders[country->ideology];
    const bool isGreatPower = country->rank == Arda::Rank::GreatPower;
    const bool leaderIsGreatPower =
        leader && leader->rank == Arda::Rank::GreatPower;
    if (!leader || (isGreatPower && !leaderIsGreatPower) ||
        (isGreatPower == leaderIsGreatPower &&
         (country->importanceScore > leader->importanceScore ||
          (country->importanceScore == leader->importanceScore &&
           country->tag < leader->tag))))
      leader = country;
  }

  // Every represented ideology gets a faction, even without a great power.
  for (const auto &[ideology, countries] : modData.greatPowerIdeologyMap) {
    if (!leaders.contains(ideology)) {
      Fwg::Utils::Logging::logLine("HOI4: No faction leader for ",
                                   Arda::Utils::ideologyToString.at(ideology),
                                   " (no country of this ideology)");
      continue;
    }

    auto factionLeader = leaders.at(ideology);
    Faction faction;
    faction.name = "Unassigned";
    faction.ideology = factionLeader->ideology;
    faction.factionLeader = factionLeader->tag;
    faction.memberTags.push_back(faction.factionLeader);
    generateFactionIdentity(faction, *factionLeader, modData.factions);
    auto ptrFaction = std::make_shared<Faction>(faction);
    factionLeader->faction = ptrFaction;
    modData.factions.push_back(ptrFaction);
  }
}

void Generator::generateWeather() {
  PrerequisiteChecker::require(PrerequisiteChecker::canGenerateWeather(*this),
                               "Generate weather");
  if (!Arda::Areas::refreshStrategicRegions(
          ardaData.areaData.superRegions, ardaData.areaData.regions,
          ignoreStrategicRegionValidationFailures))
    throw std::runtime_error("Invalid strategic regions; correct "
                             "membership/connectivity before export");
  for (auto &region : ardaData.areaData.superRegions)
    region->refreshWeather();
}

void Generator::finaliseData() { finaliseData(modConfig.exportOptions); }
void Generator::finaliseData(const Hoi4ExportOptions &options) {
  PrerequisiteChecker::require(PrerequisiteChecker::canFinalise(*this, options),
                               "Finalise HOI4 data");
  // Preflight all component inputs before createPaths clears the old export.
  const ExportResources resources(
      std::filesystem::path(Fwg::Cfg::Values().resourcePath) / "hoi4", options);
  for (const auto *relative :
       {"common/ai_strategy/default.txt", "common/ai_templates/generic.txt",
        "common/national_focus/generic.txt"}) {
    const bool needed =
        std::string_view(relative).starts_with("common/national_focus/")
            ? !options.focusTreesEventsAndDiplomacy
            : !options.customAiAndNationalSystems;
    if (needed && !std::filesystem::is_regular_file(
                      std::filesystem::path(pathcfg.gamePath) / relative))
      throw std::runtime_error("Missing vanilla export fallback: " +
                               std::string(relative));
  }
  // These optional products may have been skipped by an earlier export.
  if (options.customDecisions)
    generateRandomDecisions(modData, ardaData.areaData.regions);
  if (options.focusTreesEventsAndDiplomacy && options.generatedCountries)
    generateFocusTrees(
        modData,
        options.customAiAndNationalSystems
            ? std::string{}
            : (std::filesystem::path(Fwg::Cfg::Values().resourcePath) /
               "hoi4/export_components/without_ai" / "common/national_focus")
                      .generic_string() +
                  "/");
  if (generationState.prepared)
    return;
  if (modData.unitStacks.empty()) {
    for (auto &province : ardaData.areaData.provinces)
      province->positions.clear();
    generatePositions(terrainData, ardaData.areaData.provinces);
    for (const auto &province : ardaData.areaData.provinces)
      for (const auto &position : province->positions)
        modData.unitStacks.push_back(
            {province->ID, position.typeIndex,
             static_cast<double>(position.position.widthCenter),
             9.5 +
                 std::max(0.0f,
                          position.position.altitude /
                              static_cast<float>(
                                  Cfg::Values()
                                      .terrainConfig.referenceAltitudeHigh) *
                              0.1f *
                              static_cast<float>(
                                  255 - Cfg::Values().terrainConfig.seaLevel)),
             static_cast<double>(position.position.heightCenter),
             1.57 + position.position.rotation,
             0.01f + RandNum::getRandom<float>(0.0f, 0.5f)});
  }
  generateLogistics(shared_from_this(), modData, areaData,
                    ardaData.areaData.provinces, provinceMap, countryMap);
  // evaluateCountryStrength(modData, stats, ardaData);
  generateWeather();
  generationState.prepared = true;
}

void Generator::printStatistics() {
  gatherStatistics();

  for (auto &scores : ardaData.countryImportanceScores) {
    for (auto &entry : scores.second) {
      // auto &hoi4Country = modData.hoi4Countries[entry->tag];
      //  search the corresponding hoi4Country in hoi4COuntries by tag.
      // reinterpret this country as a shared pointer to Hoi4Country
      auto hoi4Country = std::dynamic_pointer_cast<Hoi4Country>(entry);
      Fwg::Utils::Logging::logLine(
          "Strength: ", scores.first, " ", hoi4Country->fullName, " ",
          Arda::Utils::ideologyToString.at(hoi4Country->ideology), "");
    }
  }
  Fwg::Utils::Logging::logLine("Total Industry: ", stats.militaryIndustry +
                                                       stats.civilianIndustry +
                                                       stats.navalIndustry);
  Fwg::Utils::Logging::logLine("Military Industry: ", stats.militaryIndustry);
  Fwg::Utils::Logging::logLine("Civilian Industry: ", stats.civilianIndustry);
  Fwg::Utils::Logging::logLine("Naval Industry: ", stats.navalIndustry);
  for (auto &res : ardaStats.totalResources) {
    Fwg::Utils::Logging::logLine(res.first, " ", res.second);
  }

  Fwg::Utils::Logging::logLine("World Gdp: ", ardaStats.totalWorldGdp);
  Fwg::Utils::Logging::logLine("World Population: ",
                               ardaStats.totalWorldPopulation);
  Fwg::Utils::Logging::logLine(
      "Over all countries distributed, the following amount of divisions was "
      "deployed: ");

  for (const auto &divisionTypeAmount : this->stats.divisionsByType) {
    Fwg::Utils::Logging::logLine(
        divisionTypeAmount.second, " ",
        Hoi4::divisionTypeMap.at(divisionTypeAmount.first), "s");
  }

  Fwg::Utils::Logging::logLine(
      "Over all countries distributed, the following amount of ships was "
      "deployed: ");
  for (const auto shipTypeAmount : this->stats.shipsByClass) {
    Fwg::Utils::Logging::logLine(
        shipTypeAmount.second, " ",
        Hoi4::shipClassTypeMap.at(shipTypeAmount.first), "s");
  }
}

void Generator::loadStates() {}

bool Generator::loadRivers(Fwg::Cfg &config,
                           const Fwg::Gfx::Image &riverInput) {
  auto riverCopy = riverInput;
  // replace a few colours by the colours understood by FWG
  std::map<Fwg::Gfx::Colour, Fwg::Gfx::Colour> colourMapping{
      {{0, 255, 0}, config.colours.at("riverStart")},
      {{255, 0, 0}, config.colours.at("riverEnd")},
      {{255, 252, 0}, config.colours.at("riverStartTributary")},
      {{0, 225, 255}, config.colours.at("river")},
      {{0, 200, 255}, config.colours.at("river")},
      {{0, 150, 255}, config.colours.at("river")},
      {{0, 100, 255}, config.colours.at("river")},
      {{0, 0, 255}, config.colours.at("river")},
      {{0, 0, 225}, config.colours.at("river")},
      {{0, 0, 200}, config.colours.at("river")},
      {{0, 0, 150}, config.colours.at("river")},
      {{0, 0, 100}, config.colours.at("river")},
      {{0, 85, 0}, config.colours.at("riverStart")},
      {{0, 125, 0}, config.colours.at("riverStart")},
      {{0, 158, 0}, config.colours.at("riverStart")},
      {{24, 206, 0}, config.colours.at("riverStart")}};

  // print all colours in the colourMapping
  for (const auto &pair : colourMapping) {
    Fwg::Utils::Logging::logLine("Colour Mapping: ", pair.first.toString(),
                                 " -> ", pair.second.toString());
  }

  // now replace the colours
  for (auto &pix : riverCopy.imageData) {
    if (colourMapping.find(pix) != colourMapping.end()) {
      pix = colourMapping.at(pix);
    }
  }

  // Call the base class method from FastWorldGenerator, to load the now
  // mapped river input
  return FastWorldGenerator::loadRivers(config, riverCopy);
}

bool Generator::loadRiversFromBlueMask(Fwg::Cfg &config,
                                       const Fwg::Gfx::Image &riverInput) {
  auto riverCopy = riverInput;
  const std::set<Fwg::Gfx::Colour> blueShades{
      {0, 225, 255}, {0, 200, 255}, {0, 150, 255}, {0, 100, 255}, {0, 0, 255},
      {0, 0, 225},   {0, 0, 200},   {0, 0, 150},   {0, 0, 100}};
  for (auto &pixel : riverCopy.imageData) {
    if (blueShades.contains(pixel))
      pixel = {0, 0, 255};
  }
  return FastWorldGenerator::loadRiversFromBlueMask(config, riverCopy);
}

void Generator::initImageExporter() {
  imageExporter = Gfx::Hoi4::ImageExporter(pathcfg.gamePath, "Hoi4");
}

void Generator::writeTextFiles(bool /*scenarioDetails*/) {
  writeTextFiles(modConfig.exportOptions);
}
void Generator::writeTextFiles(const Hoi4ExportOptions &options) {
  const auto exportData = modData.forExport(options);
  const ExportResources resources(
      std::filesystem::path(Fwg::Cfg::Values().resourcePath) / "hoi4", options);
  PrerequisiteChecker::require(
      PrerequisiteChecker::canWriteTextFiles(*this, options),
      "Export HOI4 text files");
  if (!Arda::Areas::refreshStrategicRegions(
          ardaData.areaData.superRegions, ardaData.areaData.regions,
          ignoreStrategicRegionValidationFailures))
    throw std::runtime_error("Invalid strategic regions; correct "
                             "membership/connectivity before export");
  using namespace Parsing::Writing;
  Fwg::Utils::Logging::logLine(
      "Writing Hoi4 mod text files to path: ",
      Fwg::Utils::userFilter(pathcfg.gameModPath, Cfg::Values().username));
  copyDescriptorFile(Fwg::Cfg::Values().resourcePath + "/hoi4/descriptor.mod",
                     pathcfg.gameModPath, pathcfg.gameModsDirectory,
                     pathcfg.modName);
  tutorials(pathcfg.gameModPath + "tutorial/tutorial.txt");
  Map::adj(pathcfg.gameModPath + "map/adjacencies.csv", areaData);
  Map::adjacencyRules(pathcfg.gameModPath + "map/adjacency_rules.txt");
  Map::ambientObjects(pathcfg.gameModPath + "map/ambient_object.txt");
  Map::supply(pathcfg.gameModPath + "map/", exportData.supplyNodeConnections,
              exportData.supplyHubs);
  Map::buildings(pathcfg.gameModPath + "map/buildings.txt",
                 exportData.hoi4States);
  Map::continents(pathcfg.gameModPath + "map/continent.txt",
                  ardaData.areaData.continents,
                  pathcfg.gameModPath +
                      "localisation/language/province_names_l_language.yml");
  Map::definition(pathcfg.gameModPath + "map/definition.csv",
                  ardaData.areaData.provinces);
  Map::strategicRegions(pathcfg.gameModPath + "map/strategicregions",
                        ardaData.areaData.superRegions,
                        modConfig.weatherChances,
                        ignoreStrategicRegionValidationFailures);
  Map::unitStacks(pathcfg.gameModPath + "map/unitstacks.txt",
                  exportData.unitStacks);
  Map::weatherPositions(pathcfg.gameModPath + "map/weatherpositions.txt",
                        ardaData.areaData.superRegions);

  const Parsing::CountryMap noCountries;
  const auto &countries =
      options.generatedCountries ? exportData.hoi4Countries : noCountries;
  Countries::commonCountryTags(
      pathcfg.gameModPath + "common/country_tags/02_countries.txt", countries);
  Countries::commonCountries(pathcfg.gameModPath + "common/countries/",
                             pathcfg.gamePath + "common/countries/colors.txt",
                             countries);

  Countries::flags(pathcfg.gameModPath + "gfx/flags/", countries);
  Countries::historyCountries(pathcfg.gameModPath + "history/countries/",
                              countries, pathcfg.gamePath,
                              Rpx::Hoi4::shipClassTypeMap);
  if (options.customDecisions)
    Common::commonDecisions(pathcfg.gameModPath + "/common/decisions/",
                            exportData.decisionData);
  if (options.generatedCountries) {
    Countries::commonCharacters(pathcfg.gameModPath + "common/characters/",
                                exportData.hoi4Countries,
                                options.customAiAndNationalSystems);

    Countries::commonNames(pathcfg.gameModPath + "common/names/00_names.txt",
                           exportData.hoi4Countries);
    Countries::historyUnits(pathcfg.gameModPath + "history/units/",
                            exportData.hoi4Countries);
    if (options.focusTreesEventsAndDiplomacy)
      Countries::foci(pathcfg.gameModPath + "common/national_focus/",
                      exportData.hoi4Countries);
    // Countries::foci(pathcfg.gameModPath + "/common/national_focus//", //
    // exportData.hoi4Countries);
  }

  Countries::ideas(pathcfg.gameModPath + "common/ideas/", countries);

  Countries::portraits(pathcfg.gameModPath + "portraits/", countries);
  Countries::states(pathcfg.gameModPath + "history/states/",
                    exportData.hoi4States, options.generatedCountries);
  Compatibility::compatibilityFactionMechanics(pathcfg.gameModPath +
                                               "common/factions/");
  Fwg::Parsing::writeFile(pathcfg.gameModPath +
                              "common/factions/goals/rpx_generated_goals.txt",
                          factionGoalDefinitions(exportData));
  auto initialFactions = factionDefinitions(exportData);
  if (!options.focusTreesEventsAndDiplomacy)
    Rpx::Parsing::replaceOccurences(initialFactions,
                                    "rpx_joining_rule_compatible",
                                    "joining_rule_has_no_offensive_war");
  Fwg::Parsing::writeFile(
      pathcfg.gameModPath +
          "common/factions/templates/rpx_generated_factions.txt",
      initialFactions);
  Compatibility::compatibilityNationalFocus(
      pathcfg.gameModPath + "common/national_focus/", pathcfg.gamePath);
  if (!options.focusTreesEventsAndDiplomacy) {
    const auto generic = std::filesystem::path(pathcfg.gamePath) /
                         "common/national_focus/generic.txt";
    std::filesystem::copy_file(
        generic,
        std::filesystem::path(pathcfg.gameModPath) /
            "common/national_focus/generic.txt",
        std::filesystem::copy_options::overwrite_existing);
  }

  if (options.customAiAndNationalSystems)
    aiStrategy(pathcfg.gameModPath + "common/", ardaData.areaData.continents);
  if (!options.customAiAndNationalSystems) {
    for (const auto *relative : {"common/ai_strategy/default.txt",
                                 "common/ai_templates/generic.txt"}) {
      const auto target = std::filesystem::path(pathcfg.gameModPath) / relative;
      std::filesystem::create_directories(target.parent_path());
      std::filesystem::copy_file(
          std::filesystem::path(pathcfg.gamePath) / relative, target,
          std::filesystem::copy_options::overwrite_existing);
    }
  }
  resources.copyScripts(pathcfg.gameModPath);
  if (!options.focusTreesEventsAndDiplomacy) {
    std::filesystem::remove(std::filesystem::path(pathcfg.gameModPath) /
                            "common/factions/rules/rpx_membership.txt");
    std::filesystem::remove(std::filesystem::path(pathcfg.gameModPath) /
                            "common/factions/rules/groups/rpx_membership.txt");
  }
  commonBookmarks(pathcfg.gameModPath + "common/bookmarks/",
                  exportData.bookmarkCountries);
  if (options.customAiAndNationalSystems || options.customDecisions) {
    const auto facilities =
        generateFacilityScripts(exportData, options.customAiAndNationalSystems);
    Fwg::Parsing::writeFile(
        pathcfg.gameModPath + "common/scripted_effects/rpx_facility_sites.txt",
        facilities.effects);
  }
  if (options.focusTreesEventsAndDiplomacy) {
    const auto narrative = generateNarrativeScripts(
        exportData,
        loadCityReportCatalogue(Fwg::Cfg::Values().resourcePath +
                                "hoi4/narrative/city_reports.json"));
    Fwg::Parsing::writeFile(
        pathcfg.gameModPath +
            "common/scripted_effects/rpx_generated_narrative.txt",
        narrative.effects);
    Fwg::Parsing::writeFile(pathcfg.gameModPath +
                                "common/on_actions/rpx_generated_narrative.txt",
                            narrative.hooks);
    Fwg::Parsing::writeFile(pathcfg.gameModPath +
                                "events/rpx_generated_places.txt",
                            narrative.events);
    const auto founding = generateFactionFoundingScripts(
        exportData, loadFactionNameCatalogue(Fwg::Cfg::Values().resourcePath +
                                             "hoi4/factions/names.json"));
    Fwg::Parsing::writeFile(
        pathcfg.gameModPath +
            "common/scripted_effects/rpx_generated_faction_founding.txt",
        founding.effects);
    Fwg::Parsing::writeFile(
        pathcfg.gameModPath +
            "common/factions/templates/rpx_generated_founding.txt",
        founding.templates);
  }
  if (options.generatedCountries)
    writeCompanyPools(pathcfg.gameModPath, pathcfg.gamePath,
                      exportData.hoi4Countries,
                      loadCompanyCatalogue(Fwg::Cfg::Values().resourcePath +
                                           "hoi4/companies/catalogue.json"));
}
void Generator::writeLocalisation() {
  writeLocalisation(modConfig.exportOptions);
}
void Generator::writeLocalisation(const Hoi4ExportOptions &options) {
  const auto exportData = modData.forExport(options);

  using namespace Parsing::Writing::Localisation;
  if (options.focusTreesEventsAndDiplomacy) {
    Parsing::Writing::Detail::localisationWrite(
        pathcfg.gameModPath +
            "/localisation/language/rpx_generated_founding_l_language.yml",
        generateFactionFoundingScripts(
            exportData,
            loadFactionNameCatalogue(Fwg::Cfg::Values().resourcePath +
                                     "hoi4/factions/names.json"))
            .localisation,
        true);
    Parsing::Writing::Detail::localisationWrite(
        pathcfg.gameModPath +
            "/localisation/language/rpx_generated_places_l_language.yml",
        generateNarrativeScripts(
            exportData,
            loadCityReportCatalogue(Fwg::Cfg::Values().resourcePath +
                                    "hoi4/narrative/city_reports.json"))
            .localisation,
        true);
  }
  if (options.generatedCountries)
    Parsing::Writing::Detail::localisationWrite(
        pathcfg.gameModPath +
            "/localisation/language/rpx_generated_factions_l_language.yml",
        factionLocalisation(exportData), true);
  if (options.customDecisions)
    decisionNames(pathcfg.gameModPath + "/localisation/language/",
                  exportData.decisionData.decisionNames);
  stateNames(pathcfg.gameModPath + "/localisation/language/",
             exportData.hoi4States);
  if (options.generatedCountries)
    countryNames(pathcfg.gameModPath + "/localisation/language/",
                 exportData.hoi4Countries, ardaData.nData);
  strategicRegionNames(pathcfg.gameModPath + "/localisation/language/",
                       ardaData.areaData.superRegions);
  victoryPointNames(pathcfg.gameModPath + "/localisation/language/",
                    exportData.hoi4States);
  const ExportResources resources(
      std::filesystem::path(Fwg::Cfg::Values().resourcePath) / "hoi4", options);
  resources.writeLocalisation(pathcfg.gameModPath);
  if (options.generatedCountries && options.focusTreesEventsAndDiplomacy)
    focusTreeLocalisation(pathcfg.gameModPath + "/localisation/",
                          exportData.hoi4Countries);
}
void Generator::writeImages() {
  PrerequisiteChecker::require(PrerequisiteChecker::canWriteImages(*this),
                               "Export HOI4 images");
  Fwg::Utils::Logging::logLine(
      "Writing Hoi4 mod image files to path: ",
      Fwg::Utils::userFilter(pathcfg.gameModPath, Cfg::Values().username));

  imageExporter.dump8BitTerrain(terrainData, climateData, ardaData.civLayer,
                                pathcfg.gameModPath + "/map/terrain.bmp",
                                "terrain", false);
  imageExporter.dump8BitCities(climateMap, ardaData.areaData.provinces,
                               pathcfg.gameModPath + "/map/cities.bmp",
                               "cities", false);
  imageExporter.dump8BitRivers(terrainData, climateData,
                               pathcfg.gameModPath + "/map/rivers", "rivers",
                               false);
  imageExporter.dump8BitTrees(terrainData, climateData, ardaData.civLayer,
                              pathcfg.gameModPath + "/map/trees.bmp", "trees",
                              false);
  imageExporter.dump8BitHeightmap(terrainData.detailedHeightMap,
                                  pathcfg.gameModPath + "/map/heightmap",
                                  "heightmap");
  imageExporter.dumpTerrainColourmap(
      Arda::Gfx::displayWorldMap(*this, Cfg::Values(), false),
      ardaData.civLayer, pathcfg.gameModPath,
      "/map/terrain/colormap_rgb_cityemissivemask_a.dds",
      gli::format::FORMAT_BGRA8_UNORM_PACK8, 2, false);
  imageExporter.dumpDDSFiles(
      terrainData.detailedHeightMap,
      pathcfg.gameModPath + "/map/terrain/colormap_water_", 8);
  imageExporter.dumpWorldNormal(
      Fwg::Gfx::Image(Cfg::Values().width, Cfg::Values().height, 24,
                      terrainData.sobelData),
      pathcfg.gameModPath + "/map/world_normal.bmp", false);

  // just copy over provinces.bmp, already in a compatible format
  Fwg::Gfx::Bmp::save(provinceMap,
                      (pathcfg.gameModPath + ("/map/provinces.bmp")).c_str());
}

void Generator::generate() {
  const auto &config = Fwg::Cfg::Values();
  if (config.width % 64 || config.height % 64) {
    throw(
        std::runtime_error("Invalid format, both width and height of the image "
                           "must be multiples of 64."));
  } else if (config.imageImportConfig.scale &&
             (config.imageImportConfig.scaleX % 64 ||
              config.imageImportConfig.scaleY % 64)) {
    throw(std::runtime_error("Invalid target dimensions for scaling mode, both "
                             "scaleX and scaleY of the image "
                             "must be multiples of 64."));
  }
  if (!createPaths())
    throw std::runtime_error("Could not create the HOI4 mod paths");
  try {
    // start with the generic stuff in the Scenario hoi4Gen
    refreshTerrain();
    // generate generic world data
    if (!genCivilisationData(civilisationGenerationMode))
      throw std::runtime_error("Civilisation generation failed");

    // non-country stuff
    auto stratFactory = []() -> std::shared_ptr<StrategicRegion> {
      return std::make_shared<StrategicRegion>();
    };
    if (!generateStrategicRegions(stratFactory)) {
      throw std::runtime_error("Could not generate HOI4 strategic regions");
    }
    // generate state information
    regenerateStateData();
    if (civilisationGenerationMode == CivilisationGenerationMode::Simulation)
      deriveCountriesFromSimulation();
    else {
      generateCountries(ardaFactories.countryFactory);
      recalculateCountryDetails();
    }

    finaliseData();

  } catch (std::exception &e) {
    std::string error = "Error while generating the Hoi4 Module.\n";
    error += "Error is: \n";
    error += e.what();
    Fwg::Utils::Logging::logLine(error);
    throw;
  }
  // now start writing game files
  try {
    writeImages();
    writeTextFiles(true);
    writeLocalisation();
  } catch (std::exception &e) {
    std::string error = "Error while dumping and writing files.\n";
    error += "Error is: \n";
    error += e.what();
    Fwg::Utils::Logging::logLine(error);
    throw;
  }
  // now if everything worked, print info about world and pause for user to
  // see
  printStatistics();
}
void Generator::readHoi(std::string &path) {
  path.append("/");
  auto &config = Fwg::Cfg::Values();
  bool bufferedCut = config.imageImportConfig.cut;
  config.imageImportConfig.cut = false;
  auto heightmap = Fwg::IO::Reader::readGenericImage(
      path + "map/heightmap.bmp", config.imageReadContext(), false);
  loadHeight(config, heightmap);
  genSobelMap(config);
  genLand();
  loadClimate(config, Fwg::IO::Reader::readGenericImage(
                          path + "map/terrain.bmp", config.imageReadContext()));
  provinceMap = Fwg::IO::Reader::readGenericImage(path + "map/provinces.bmp",
                                                  config.imageReadContext());
  //// read in game or mod files
  climateData.habitabilities.resize(provinceMap.size());
  Hoi4::Parsing::Reading::readProvinces(path, "provinces.bmp", areaData);
  wrapupProvinces(config);
  // get the provinces into ardaProvinces
  mapProvinces();
  // load existing states: we first get all the state files and parse their
  // provinces for land regions (including lakes) then we need to get the
  // strategic region files, and for every strategic region that is a sea
  // state, we create a sea region? Hoi4::Parsing::Reading::readStates(path,
  // hoi4Gen);

  // ensure continents are created via the details in definition.csv.
  // Which means we also need to load the existing continents file to match
  // those with each other, so another export does not overwrite the
  // continents
  std::map<int, Areas::Continent> continents;
  for (auto &prov : areaData.provinces) {
    if (prov->continent->ID != -1) {
      if (continents.find(prov->continent->ID) == continents.end()) {
        Areas::Continent continent(prov->continent->ID);
        continents.insert({prov->continent->ID, continent});
      } else {
        continents.at(prov->continent->ID).provinces.push_back(prov);
      }
    }
  }
  // areaData.continents.clear();
  // for (auto &c : continents) {
  //   areaData.continents.push_back(c.second);
  // }

  // get the provinces into ardaProvinces
  // mapProvinces();
  // get the states from files to initialize ardaRegions
  // Hoi4::Parsing::Reading::readStates(gamePath, *hoi4Gen);
  // try {
  //  mapRegions();
  //} catch (std::exception& e) {
  //  Fwg::Utils::Logging::logLine("Error while mapping regions, ", e.what());
  //};
  //// read the colour codes from the game/mod files
  // countryColourMap =
  //     Hoi4::Parsing::Reading::readColourMapping(pathcfg.gamePath);
  //// now initialize hoi4 states from the ardaRegions
  // mapTerrain();
  // for (auto &c : countries) {
  //   auto fCol = countryColourMap.valueSearch(c.first);
  //   if (fCol != Fwg::Gfx::Colour{0, 0, 0}) {
  //     c.second->colour = fCol;
  //   } else {
  //     do {
  //       // generate random colour as long as we have a duplicate
  //       c.second->colour = Fwg::Gfx::Colour(RandNum::getRandom(1, 254),
  //                                           RandNum::getRandom(1, 254),
  //                                           RandNum::getRandom(1, 254));
  //     } while (countryColourMap.find(c.second->colour));
  //     countryColourMap.setValue(c.second->colour, c.first);
  //   }
  // }
  // mapCountries();
  //// read in further state details from map files
  // Hoi4::Parsing::Reading::readAirports(pathcfg.gamePath,
  // modData.hoi4States);
  // Hoi4::Parsing::Reading::readRocketSites(pathcfg.gamePath,
  //                                         modData.hoi4States);
  // Hoi4::Parsing::Reading::readBuildings(pathcfg.gamePath,
  // modData.hoi4States);
  // Hoi4::Parsing::Reading::readSupplyNodes(pathcfg.gamePath,
  //                                         modData.hoi4States);
  // Hoi4::Parsing::Reading::readWeatherPositions(pathcfg.gamePath,
  //                                              modData.hoi4States);
  config.imageImportConfig.cut = bufferedCut;
}

void Generator::save(const std::string &path, const Fwg::Cfg &config) {
  // take every superregion, cast it to a strategic region
  for (auto &superRegion : ardaData.areaData.superRegions) {
    auto stratRegion = std::make_shared<StrategicRegion>();
    stratRegion->forceStrategicRegionLink();
  }
  std::ofstream file(path, std::ios::binary);
  boost::archive::binary_oarchive ar(file);
  saveFwgData(ar, config);
  ar << ardaData.areaData.continents << ardaData.areaData.regions
     << ardaData.areaData.provinces << ardaData.areaData.superRegions;
  ar << ardaData.countries << ardaData.civData << ardaData.nData;
  ar << countryMap << superRegionMap;
  ar << ardaData.civLayer;
  ar << gameType << exportWidth << exportHeight;
  ar << pathcfg;
  ar << modData.hoi4States << modData.hoi4Countries;
  ar << modData.unitStacks;
  ar << modData.supplyNodeConnections << modData.supplyHubs;
  ar << generationState;
  ar << modConfig.resources << modConfig.weatherChances
     << modConfig.startingArmyStrengthFactor
     << modConfig.startingNavyStrengthFactor
     << modConfig.startingAirforceStrengthFactor
     << modConfig.researchSlotOverride << civilisationGenerationMode;
  ar << modConfig.exportOptions;
  ar << modData.factions;
  ar << modData.decisionData;
  archiveScenarioSimulation(ar, ardaData.simulationExport);
  saveArdaState(ar);
}

void Generator::load(const std::string &path, Fwg::Cfg &config) {
  std::ifstream file(path, std::ios::binary);
  boost::archive::binary_iarchive ar(file);
  loadFwgData(ar, config);
  ar >> ardaData.areaData.continents >> ardaData.areaData.regions >>
      ardaData.areaData.provinces >> ardaData.areaData.superRegions;
  ar >> ardaData.countries >> ardaData.civData >> ardaData.nData;
  ar >> countryMap >> superRegionMap;
  ar >> ardaData.civLayer;
  ar >> gameType >> exportWidth >> exportHeight;
  ar >> pathcfg;
  ar >> modData.hoi4States >> modData.hoi4Countries;
  ar >> modData.unitStacks;
  ar >> modData.supplyNodeConnections >> modData.supplyHubs;
  Hoi4GenerationState restoredReadiness;
  ar >> restoredReadiness;
  ar >> modConfig.resources >> modConfig.weatherChances >>
      modConfig.startingArmyStrengthFactor >>
      modConfig.startingNavyStrengthFactor >>
      modConfig.startingAirforceStrengthFactor >>
      modConfig.researchSlotOverride >> civilisationGenerationMode;
  ar >> modConfig.exportOptions;
  for (const auto status :
       {restoredReadiness.economy, restoredReadiness.resources,
        restoredReadiness.countries})
    if (status != Fwg::Availability::Unavailable &&
        status != Fwg::Availability::Available)
      throw std::invalid_argument("Invalid saved HOI4 readiness");
  ar >> modData.factions;
  ar >> modData.decisionData;
  archiveScenarioSimulation(ar, ardaData.simulationExport);

  auto restoredUnitStacks = std::move(modData.unitStacks);
  mapProvinces();
  Fwg::Areas::Provinces::Detail::createProvinceMap(areaData.provinces,
                                                   areaData.provinceColourMap);
  Fwg::Areas::Provinces::Detail::PostProcessing::evaluateProvinceNeighbours(
      provinceMap, areaData.provinces, areaData.provinceColourMap);
  Fwg::Areas::Regions::evaluateRegionNeighbours(
      areaData.regions, areaGenerationContext(Fwg::Cfg::Values()));
  bindStateViews();
  refreshCountryTerritoryData();
  modData.unitStacks = std::move(restoredUnitStacks);
  mapContinents();
  loadArdaState(ar, config);
  restoreHoi4State(restoredReadiness);
}

} // namespace Rpx::Hoi4

namespace Rpx::Hoi4 {
bool Generator::generateRemaining() {
  if (!Arda::ArdaGen::generateRemaining())
    return false;
  return completeScenario();
}

void Generator::completeCountryDetails() {
  if (!hasCountryDetailsData()) {
    PrerequisiteChecker::require(
        PrerequisiteChecker::canGenerateCountryDetails(*this),
        "Complete country details");
    refreshCountryTerritoryData();
    if (civilisationGenerationMode == CivilisationGenerationMode::Simulation &&
        !ardaData.simulationExport.polities.empty())
      applySimulationPolitics(true);
    recalculateCountryDetails(true);
  }
  if (!hasMilitaryData())
    generateInitialMilitary();
}

bool Generator::completeScenario() {
  try {
    if (!hasCountriesData()) {
      if (!ardaData.countries.empty())
        throw std::runtime_error(
            "Existing countries have incomplete ownership. Repair the map or "
            "explicitly replace the country distribution.");
      if (civilisationGenerationMode == CivilisationGenerationMode::Simulation)
        deriveCountries(ardaFactories.countryFactory);
      else
        generateCountries(ardaFactories.countryFactory);
    }
    if (!hasStateEconomyData()) {
      generateStateEconomy(true, true, true, true);
    }
    if (!hasStateResourcesData()) {
      generateStateResources();
    }
    completeCountryDetails();
    const auto ready = PrerequisiteChecker::canExportMod(*this);
    if (!ready.ready())
      ready.logMissing("complete remaining HOI4 data");
    else
      finaliseData();
    return ready.ready();
  } catch (const std::exception &error) {
    Fwg::Utils::Logging::logLine("Remaining HOI4 generation failed: ",
                                 error.what());
    return false;
  }
}
} // namespace Rpx::Hoi4
