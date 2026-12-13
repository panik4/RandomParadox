#include "hoi4/Hoi4Generator.h"
#include "areas/SuperRegion.h"
#include "civilisation/Topography.h"
#include "generic/StrategicRegion.h"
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
  // Resource targets for generated worlds, scaled from base-game references.
  this->modConfig.resources = {
      {"aluminium",
       {hoi4Conf.get<double>("hoi4.aluminiumFactor"), 3507.0, 0.3}},
      {"coal", {hoi4Conf.get<double>("hoi4.coalFactor"), 6000.0, 0.2}},
      {"chromium", {hoi4Conf.get<double>("hoi4.chromiumFactor"), 3125.0, 0.2}},
      {"oil", {hoi4Conf.get<double>("hoi4.oilFactor"), 3660.0, 0.1}},
      {"rubber", {hoi4Conf.get<double>("hoi4.rubberFactor"), 1029.0, 0.1}},
      {"steel", {hoi4Conf.get<double>("hoi4.steelFactor"), 7686.0, 0.5}},
      {"tungsten", {hoi4Conf.get<double>("hoi4.tungstenFactor"), 2376.0, 0.2}}};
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
  // force defaults for the game, if not set otherwise
  if (config.areaConfig.regions.targetLandAmount == 0 &&
      config.areaConfig.regions.autoLandParameters)
    config.areaConfig.regions.targetLandAmount = 640;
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
  ardaConfig.calculateTargetWorldPopulation();
  ardaConfig.calculateTargetWorldGdp();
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
  if (config.debugLevel > 5) {
    const std::map<std::string, Fwg::Gfx::Colour> palette = {
        {"sea", config.climateConfig.climateColours.at("ocean")},
        {"lake", config.colours.at("lake")},
        {"urban", config.topographyOverlayColours.at("urban")},
        {"marsh", config.topographyOverlayColours.at("marsh")},
        {"mountain", config.terrainConfig.elevationColours.at("mountains")},
        {"hills", config.terrainConfig.elevationColours.at("hills")},
        {"forest", Fwg::Gfx::Colour(16, 40, 8)},
        {"jungle", config.climateConfig.climateColours.at("tropicsrainforest")},
        {"desert", config.climateConfig.climateColours.at("desert")},
        {"plains", config.terrainConfig.elevationColours.at("plains")}};
    Png::save(Arda::Gfx::displayTerrainTypes(ardaData.areaData.provinces,
                                             config.width, config.height,
                                             palette),
              config.mapsPath + "debug/typeMap.png");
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
  if (changed)
    invalidateCountryDetails();
  if (replaced) {
    modData.factions.clear();
    modData.greatPowerIdeologyMap.clear();
    for (const auto &country : nextCountries)
      country->faction = nullptr;
  }
  for (size_t i = 0; i < nextCountries.size(); ++i)
    nextCountries[i]->hoi4Regions = std::move(nextStates[i]);
  modData.hoi4Countries = std::move(nextCountries);
}
void Generator::generateStateSpecifics() {
  invalidateStateEconomyData();
  PrerequisiteChecker::require(
      PrerequisiteChecker::canGenerateStateEconomy(*this),
      "Generate state economy");
  Rpx::Hoi4::generateStateSpecifics(modData, stats, ardaConfig, areaData,
                                    terrainData, ardaData.areaData.regions,
                                    provinceMap);
  generationState.economy = Fwg::Availability::Available;
  if (imageProgress && countryMap.size())
    imageProgress(visualiseCountries(countryMap, worldMap), {});
}

void Generator::generateStateResources() {
  invalidateStateResourceData();
  PrerequisiteChecker::require(PrerequisiteChecker::canGenerateResources(*this),
                               "Generate state resources");
  Rpx::Hoi4::generateStateResources(modConfig, ardaConfig, areaData,
                                    climateData, shared_from_this());
  gatherStatistics();
  generationState.resources = Fwg::Availability::Available;
  if (imageProgress && countryMap.size())
    imageProgress(visualiseCountries(countryMap, worldMap), {});
}

bool Generator::exportReady() const {
  for (const auto &country : modData.hoi4Countries) {
    if (!ardaData.countries.contains(country->tag))
      return false;
    for (const auto &region : country->ownedRegions) {
      if (std::find(modData.hoi4States.begin(), modData.hoi4States.end(),
                    region) == modData.hoi4States.end() ||
          region->owner != country)
        return false;
    }
  }
  for (const auto &faction : modData.factions) {
    if (!ardaData.countries.contains(faction->factionLeader))
      return false;
    for (const auto &tag : faction->memberTags)
      if (!ardaData.countries.contains(tag))
        return false;
  }
  return hasStateEconomyData() && hasStateResourcesData() &&
         hasCountryDetailsData();
}

void Generator::regenerateStateData() {
  invalidateStateResourceData();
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

void Generator::refreshMilitaryInputs() {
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
    country->researchSlots =
        Detail::researchSlotCount(country->technologyLevel, rankModifier);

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
  const auto prerequisites = PrerequisiteChecker::canRecalculateMilitary(*this);
  clearCountryForces();
  for (const auto &country : modData.hoi4Countries) {
    if (!country)
      continue;
    country->hullTech.clear();
    country->navyTechs.clear();
    country->shipClasses.clear();
    country->infantryTechs.clear();
    country->armorTechs.clear();
    country->airTechs.clear();
    country->industryElectronicTechs.clear();
  }
  PrerequisiteChecker::require(prerequisites, "Recalculate country military");
  refreshCountryTerritoryData();
  refreshMilitaryInputs();
  generateCountryTechnologies();
  generateCountryForces();
  generationState.countries = Fwg::Availability::Available;
}
void Generator::regenerateCountryForces() {
  const auto prerequisites = PrerequisiteChecker::canRecalculateMilitary(*this);
  clearCountryForces();
  PrerequisiteChecker::require(prerequisites, "Regenerate country forces");
  refreshCountryTerritoryData();
  refreshMilitaryInputs();
  generateCountryForces();
  generationState.countries = Fwg::Availability::Available;
}
void Generator::recalculateCountryDetails() {
  generateHardCountrySpecifics();
  if (modData.factions.empty())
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
    // select a random country ideology
    for (auto &popularity : country->parties) {
      popularity = RandNum::getRandom(1, 100);
    }
    country->normalisePartyPopularities();

    const auto previousIdeology = country->ideology;
    country->ideology =
        selectPartyIdeology(country->parties, RandNum::getRandom(0, 4) == 0);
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
        onlyMissing && country->detailsInitialized && !authoredName.empty();
    applyPoliticalDetails(*country, previousIdeology, ardaData.nData);
    if (preserveName)
      country->fullName = authoredName;
    country->politicsInitialized = true;
  }
  // now that politics are settled, AND hard data has been generated, we can
  // balance the great powers and factions
}

void Generator::generateHardCountrySpecifics() {
  modData.unitStacks.clear();
  invalidateCountryMechanics();
  PrerequisiteChecker::require(
      PrerequisiteChecker::canGenerateCountryDetails(*this),
      "Generate country details");
  refreshCountryTerritoryData();
  Fwg::Utils::Logging::logLine("HOI4: Choosing uniforms");

  Fwg::Utils::Randomisation::resetRandomisation();
  for (auto &country : modData.hoi4Countries) {
    if (!country->ownedRegions.size())
      continue;
    // clear some info from all owned regions
    for (auto &region : country->hoi4Regions) {
      region->airBase = nullptr;
    }
    // refresh the provinces
    country->evaluateProvinces();
    if (!country->detailsInitialized || country->gfxCulture.empty()) {
      assignAppearance(*country);
    }
  }
  refreshMilitaryInputs();
  generateCountryTechnologies();
  generateCountryForces();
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
  distributeVictoryPoints(modData, ardaData.areaData.provinces);
  generationState.countries = Fwg::Availability::Available;
  if (imageProgress && countryMap.size())
    imageProgress(visualiseCountries(countryMap, worldMap), {});
}

void Generator::deriveCountrySpecificsFromSimulation() {
  PrerequisiteChecker::require(
      PrerequisiteChecker::canGenerateCountryDetails(*this),
      "Derive country details");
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
    if (onlyMissing && country->politicsInitialized)
      continue;
    if (country->ownedRegions.empty())
      continue;

    const auto polity =
        ardaData.simulationExport.polities.find(country->polityID);
    if (polity == ardaData.simulationExport.polities.end())
      continue;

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
    country->politicsInitialized = true;
  }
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
    if (country->ownedRegions.empty())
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
    if (country->ownedRegions.empty())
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

void Generator::finaliseData() {
  PrerequisiteChecker::require(PrerequisiteChecker::canFinalise(*this),
                               "Finalise HOI4 data");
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
  generateRandomDecisions(modData, ardaData.areaData.regions);
  generateFocusTrees(modData);
  generateWeather();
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

void Generator::writeTextFiles(bool scenarioDetails) {
  PrerequisiteChecker::require(PrerequisiteChecker::canWriteTextFiles(*this),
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
  Map::adj(pathcfg.gameModPath + "map/adjacencies.csv");
  Map::adjacencyRules(pathcfg.gameModPath + "map/adjacency_rules.txt");
  Map::ambientObjects(pathcfg.gameModPath + "map/ambient_object.txt");
  Map::supply(pathcfg.gameModPath + "map/", modData.supplyNodeConnections,
              modData.supplyHubs);
  Map::buildings(pathcfg.gameModPath + "map/buildings.txt", modData.hoi4States);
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
                  modData.unitStacks);
  Map::weatherPositions(pathcfg.gameModPath + "map/weatherpositions.txt",
                        ardaData.areaData.superRegions);

  Countries::commonCountryTags(pathcfg.gameModPath +
                                   "common/country_tags/02_countries.txt",
                               modData.hoi4Countries);
  Countries::commonCountries(pathcfg.gameModPath + "common/countries/",
                             pathcfg.gamePath + "common/countries/colors.txt",
                             modData.hoi4Countries);

  Countries::flags(pathcfg.gameModPath + "gfx/flags/", modData.hoi4Countries);
  Countries::historyCountries(pathcfg.gameModPath + "history/countries/",
                              modData.hoi4Countries, pathcfg.gamePath,
                              Rpx::Hoi4::shipClassTypeMap);
  if (scenarioDetails) {
    Common::commonDecisions(pathcfg.gameModPath + "/common/decisions/",
                            modData.decisionData);

    Countries::commonCharacters(pathcfg.gameModPath + "common/characters/",
                                modData.hoi4Countries);

    Countries::commonNames(pathcfg.gameModPath + "common/names/00_names.txt",
                           modData.hoi4Countries);
    Countries::historyUnits(pathcfg.gameModPath + "history/units/",
                            modData.hoi4Countries);
    Countries::ideas(pathcfg.gameModPath + "common/ideas/",
                     modData.hoi4Countries);
    Countries::foci(pathcfg.gameModPath + "common/national_focus/",
                    modData.hoi4Countries);
    // Countries::foci(pathcfg.gameModPath + "/common/national_focus//", //
    // modData.hoi4Countries);
  }

  Countries::portraits(pathcfg.gameModPath + "portraits/",
                       modData.hoi4Countries);
  Countries::states(pathcfg.gameModPath + "history/states/",
                    modData.hoi4States);
  Compatibility::compatibilityFactionMechanics(pathcfg.gameModPath +
                                               "common/factions/");
  Fwg::Parsing::writeFile(pathcfg.gameModPath +
                              "common/factions/goals/rpx_generated_goals.txt",
                          factionGoalDefinitions(modData));
  Fwg::Parsing::writeFile(
      pathcfg.gameModPath +
          "common/factions/templates/rpx_generated_factions.txt",
      factionDefinitions(modData));
  Compatibility::compatibilityNationalFocus(
      pathcfg.gameModPath + "common/national_focus/", pathcfg.gamePath);

  aiStrategy(pathcfg.gameModPath + "common/", ardaData.areaData.continents);
  // copy in generic events
  events(pathcfg.gameModPath);
  onActions(pathcfg.gameModPath);
  commonBookmarks(pathcfg.gameModPath + "common/bookmarks/",
                  modData.bookmarkCountries);
  dynamicModifiers(Fwg::Cfg::Values().resourcePath +
                       "/hoi4/common/dynamic_modifiers/",
                   pathcfg.gameModPath + "common/dynamic_modifiers/");
  scriptedEffects(Fwg::Cfg::Values().resourcePath +
                      "/hoi4/common/scripted_effects/",
                  pathcfg.gameModPath + "common/scripted_effects/");
  scriptedTriggers(Fwg::Cfg::Values().resourcePath +
                       "/hoi4/common/scripted_triggers/",
                   pathcfg.gameModPath + "common/scripted_triggers/");
  // Authored diplomacy/facility assets are separate from resource decisions.
  for (const auto *relative :
       {"common/opinion_modifiers/rpx_foreign_policy.txt",
        "common/decisions/rpx_foreign_policy.txt",
        "common/decisions/categories/rpx_foreign_policy.txt",
        "common/decisions/rpx_facilities.txt",
        "common/decisions/categories/rpx_facilities.txt"}) {
    const auto source = std::filesystem::path(Fwg::Cfg::Values().resourcePath) /
                        "hoi4" / relative;
    if (std::filesystem::is_regular_file(source)) {
      const auto target = std::filesystem::path(pathcfg.gameModPath) / relative;
      std::filesystem::create_directories(target.parent_path());
      std::filesystem::copy_file(
          source, target, std::filesystem::copy_options::overwrite_existing);
    }
  }
  const auto facilities = generateFacilityScripts(modData);
  Fwg::Parsing::writeFile(pathcfg.gameModPath +
                              "common/scripted_effects/rpx_facility_sites.txt",
                          facilities.effects);
  const auto narrative = generateNarrativeScripts(
      modData, loadCityReportCatalogue(Fwg::Cfg::Values().resourcePath +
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
      modData, loadFactionNameCatalogue(Fwg::Cfg::Values().resourcePath +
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
void Generator::writeLocalisation() {

  using namespace Parsing::Writing::Localisation;
  Parsing::Writing::Detail::localisationWrite(
      pathcfg.gameModPath +
          "/localisation/language/rpx_generated_founding_l_language.yml",
      generateFactionFoundingScripts(
          modData, loadFactionNameCatalogue(Fwg::Cfg::Values().resourcePath +
                                            "hoi4/factions/names.json"))
          .localisation,
      true);
  Parsing::Writing::Detail::localisationWrite(
      pathcfg.gameModPath +
          "/localisation/language/rpx_generated_places_l_language.yml",
      generateNarrativeScripts(
          modData, loadCityReportCatalogue(Fwg::Cfg::Values().resourcePath +
                                           "hoi4/narrative/city_reports.json"))
          .localisation,
      true);
  Parsing::Writing::Detail::localisationWrite(
      pathcfg.gameModPath +
          "/localisation/language/rpx_generated_factions_l_language.yml",
      factionLocalisation(modData), true);
  decisionNames(pathcfg.gameModPath + "/localisation/language/",
                modData.decisionData.decisionNames);
  stateNames(pathcfg.gameModPath + "/localisation/language/",
             modData.hoi4Countries);
  countryNames(pathcfg.gameModPath + "/localisation/language/",
               modData.hoi4Countries, ardaData.nData);
  strategicRegionNames(pathcfg.gameModPath + "/localisation/language/",
                       ardaData.areaData.superRegions);
  victoryPointNames(pathcfg.gameModPath + "/localisation/language/",
                    modData.hoi4States);
  predefinedLocalisation(pathcfg.gameModPath + "/localisation/");
  focusTreeLocalisation(pathcfg.gameModPath + "/localisation/",
                        modData.hoi4Countries);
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
  imageExporter.dump8BitCities(
      climateMap, pathcfg.gameModPath + "/map/cities.bmp", "cities", false);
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
      Arda::Gfx::displayWorldMap(*this, Cfg::Values()), ardaData.civLayer,
      pathcfg.gameModPath, "/map/terrain/colormap_rgb_cityemissivemask_a.dds",
      gli::format::FORMAT_BGR8_UNORM_PACK32, 2, false);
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
  ar << modData.supplyNodeConnections;
  ar << generationState;
  ar << modData.factions;
  ar << modData.decisionData;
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
  ar >> modData.supplyNodeConnections;
  Hoi4GenerationState restoredReadiness;
  ar >> restoredReadiness;
  for (const auto status :
       {restoredReadiness.economy, restoredReadiness.resources,
        restoredReadiness.countries})
    if (status != Fwg::Availability::Unavailable &&
        status != Fwg::Availability::Available)
      throw std::invalid_argument("Invalid saved HOI4 readiness");
  ar >> modData.factions;
  ar >> modData.decisionData;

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
  try {
    if (!hasStateEconomyData()) {
      regenerateStateEconomy();
    }
    if (!hasStateResourcesData()) {
      generateStateResources();
    }
    if (!hasCountryDetailsData()) {
      if (civilisationGenerationMode == CivilisationGenerationMode::Simulation)
        applySimulationPolitics(true);
      recalculateCountryDetails();
    }
    const auto ready = PrerequisiteChecker::canExportMod(*this);
    if (!ready.ready())
      ready.logMissing("complete remaining HOI4 data");
    return ready.ready();
  } catch (const std::exception &error) {
    Fwg::Utils::Logging::logLine("Remaining HOI4 generation failed: ",
                                 error.what());
    return false;
  }
}
} // namespace Rpx::Hoi4
