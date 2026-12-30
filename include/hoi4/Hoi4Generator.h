#pragma once
#include "FastWorldGenerator.h"
#include "areas/SuperRegion.h"
#include "countries/Country.h"
#include "generic/ModGenerator.h"
#include "generic/StrategicRegion.h"
#include "hoi4/Hoi4Army.h"
#include "hoi4/Hoi4Country.h"
#include "hoi4/Hoi4CountryGen.h"
#include "hoi4/Hoi4DataStructures.h"
#include "hoi4/Hoi4DecisionGen.h"
#include "hoi4/Hoi4ForceGen.h"
#include "hoi4/Hoi4GenerationState.h"
#include "hoi4/Hoi4ImageExporter.h"
#include "hoi4/Hoi4Parsing.h"
#include "hoi4/Hoi4ProvGen.h"
#include "hoi4/Hoi4Region.h"
#include "hoi4/Hoi4StateGen.h"
#include "hoi4/Hoi4SupplyGen.h"
#include "hoi4/Hoi4TechGen.h"
#include "io/GenericParsing.h"
#include "utils/RpxUtils.h"
#include <array>
#include <set>

namespace Rpx::Hoi4 {

class Generator : public Rpx::ModGenerator {
  // a hoi4 specific image exporter
  Gfx::Hoi4::ImageExporter imageExporter;
  Hoi4Stats stats;
  Hoi4GenerationState generationState;
  void invalidateCountryMechanics();
  void clearCountryForces();
  void invalidateStateEconomyData();
  void invalidateStateResourceData();
  void bindStateViews();
  void refreshStateIndustryTotals();

protected:
  void restoreHoi4State(const Hoi4GenerationState &state);
  void invalidateGameAreas() override;
  void economyDataChanged() override;
  void invalidateGameSimulationData() override;
  void onGameEnvironmentInvalidated() override;
  void invalidateGameLocationData() override;

public:
  using Fwg::FastWorldGenerator::loadRivers;
  using Fwg::FastWorldGenerator::loadRiversFromBlueMask;
  Hoi4Config modConfig;
  Hoi4Data modData;

  // constructors/destructors
  Generator(const std::string &configSubFolder,
            const boost::property_tree::ptree &rpdConf);
  ~Generator();
  // member functions
  bool createPaths();
  void configureModGen(const std::string &configSubFolder,
                       const std::string &username,
                       const boost::property_tree::ptree &rpdConf) override;

  void mapRegions();
  virtual void mapTerrain();
  // initialize states
  void mapCountries();

  Hoi4GenerationState hoi4StateSnapshot() const { return generationState; }
  bool hasMappedStateData() const;
  bool hasMappedCountryData() const;
  bool hasStateEconomyData() const;
  bool hasStateResourcesData() const;
  bool hasCountryDetailsData() const;
  bool hasMilitaryData() const;
  void onResourceConfigurationChanged();
  void onIndustryConfigurationChanged();
  void onMilitaryConfigurationChanged(unsigned branches = UpdateMilitary);
  void onStateEconomyEdited(unsigned affected = UpdateMilitary |
                                                UpdateFactions);
  void onStateResourcesEdited();
  void onScenarioNamesEdited() { generationState.prepared = false; }
  void onCountryTerritoryEdited();
  void onCountryIdentityEdited(Hoi4Country &country);
  void onCountryPoliticsEdited(Hoi4Country &country);
  void invalidateStateEconomy() { invalidateStateEconomyData(); }
  void invalidateResources();
  void invalidateCountryDetails();
  void regenerateStateData();
  bool exportReady() const;
  bool generateRemaining() override;
  void regenerateCharactersAndAppearance();
  void rebuildFactions(bool rebalanceGovernments = false);
  void regenerateStateEconomy();
  void recalculateCountryDetails(bool preserveMilitary = false);
  void generateInitialMilitary();
  void regenerateCountryPolitics() { generateSoftCountryDetails(); }
  void generateStateSpecifics();
  void generateStateEconomy(bool industry, bool infrastructure, bool sites,
                            bool preserveAuthored);
  void generateStateResources();
  void refreshCountryTerritoryData();
  void generateCountryTechnologies();
  void generateCountryForces();
  void recalculateCountryMilitaryData();
  void regenerateCountryForces();
  void regenerateMilitaryBranches(unsigned branches,
                                  const std::string &tag = {});
  void updateResearchSlots();
  std::vector<Faction> factionDraft() const;
  void applyFactionDraft(std::vector<Faction> factions);
  unsigned pendingOptionalUpdates() const;
  void recalculateOptionals(unsigned updates);
  bool completeScenario();
  void completeCountryDetails();

private:
  void refreshMilitaryInputs();

public:
  // politics: names, ideology, party popularity, elections
  void generateSoftCountryDetails(bool onlyMissing = false);
  void nameCountries() override;
  // area dependent country specifics: unit gen, tech, characters, army/navy/air
  // focus, naval bases, airports, logistics
  void generateHardCountrySpecifics(bool preserveMilitary = false);
  void deriveCountrySpecificsFromSimulation();
  Fwg::PrerequisiteResult countryDerivationPrerequisites() const override;
  void deriveCountriesFromSimulation() override;
  void applySimulationPolitics(bool onlyMissing = false);
  // Balance aggregate ideology strength with at most four government changes.
  void balanceGreatPowers();
  // Prefer great-power leaders; otherwise use the strongest same-ideology
  // country.
  void generateAndBalanceFactions();
  // generate weather per strategic region, from baseprovinces
  void generateWeather();

  // calculate how strong each country is
  void finaliseData();
  void finaliseData(const Hoi4ExportOptions &options);

  // print world info to console
  void printStatistics();

  void loadStates();
  virtual bool loadRivers(Fwg::Cfg &config,
                          const Fwg::Gfx::Image &riverInput) override;
  virtual bool
  loadRiversFromBlueMask(Fwg::Cfg &config,
                         const Fwg::Gfx::Image &riverInput) override;

  virtual void generate();
  virtual void initImageExporter();
  void writeLocalisation();
  void writeLocalisation(const Hoi4ExportOptions &options);
  virtual void writeTextFiles(bool scenarioDetails);
  void writeTextFiles(const Hoi4ExportOptions &options);
  virtual void writeImages();
  void save(const std::string &path, const Fwg::Cfg &config) override;
  void load(const std::string &path, Fwg::Cfg &config) override;
  const Gfx::Hoi4::ImageExporter &getImageExporter() const {
    return imageExporter;
  }

  void readHoi(std::string &gamePath);
};
} // namespace Rpx::Hoi4
