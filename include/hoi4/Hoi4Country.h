#pragma once
#include "Hoi4Region.h"
#include "countries/Country.h"
#include "hoi4/Hoi4Armor.h"
#include "hoi4/Hoi4Army.h"
#include "hoi4/Hoi4Navies.h"
#include "hoi4/Hoi4Utils.h"
#include "utils/SerialisationFwd.h"
#include <array>
#include <string>
#include <vector>

namespace Rpx::Hoi4 {

struct CompanyAssignment {
  std::string profileId, displayName;
  template <class Archive> void serialize(Archive &ar, unsigned int) {
    ar & profileId & displayName;
  }
  bool operator==(const CompanyAssignment &) const = default;
};

class Hoi4Country : public Arda::Country {
public:
  bool detailsInitialized = false;
  bool politicsInitialized = false;
  unsigned importedCountryFields = 0;
  bool authoredPolitics = false;
  bool authoredAppearance = false;
  std::array<float, 3> forceStrengthOverrides{-1.0f, -1.0f, -1.0f};
  int researchSlotOverride = -1;
  unsigned militaryUpdates = 0;
  float forceStrengthFactor(std::size_t service, float fallback) const {
    const auto value = forceStrengthOverrides.at(service);
    return value < 0.0f ? fallback : value;
  }
  bool hasImportedField(unsigned column) const {
    return (importedCountryFields & (1u << column)) != 0;
  }
  Hoi4Country();
  Hoi4Country(std::string tag, int ID, std::string name, std::string adjective,
              Arda::Gfx::Flag flag);
  Hoi4Country(Arda::Country &country,
              std::vector<std::shared_ptr<Hoi4::Region>> &hoi4Region);
  ~Hoi4Country();
  std::string maleNamePool, femaleNamePool, surnamePool;
  void generateNamePools();
  std::string fullName;
  std::string gfxCulture;
  // politics
  std::string conscriptionLaw;
  std::string economyLaw;
  std::string tradeLaw;
  bool allowElections = false;
  std::array<int, 4> parties = {25, 25, 25, 25};
  void normalisePartyPopularities();
  std::string lastElection = "1933.1.1";
  int warSupport = 0;
  int stability = 0;
  std::shared_ptr<Faction> faction = nullptr;

  // mapdata
  int victoryPoints = 0;
  std::vector<std::shared_ptr<Region>> hoi4Regions;
  // typedef doctrineType mytype;
  // national focus
  std::string focusTree;
  std::string ideas;
  std::vector<CompanyAssignment> companies;
  // navy
  int totalNavyStrength = 0;
  std::map<NavalHullType, std::vector<TechEra>> hullTech;
  std::map<TechEra, std::vector<Technology>> navyTechs;
  std::map<ShipClassType, std::vector<ShipClass>> shipClasses;
  std::vector<std::shared_ptr<Ship>> ships;
  std::vector<Fleet> fleets;
  int convoyAmount = 0;

  // army
  double totalArmyStrength = 0.0;
  std::vector<int> units;
  std::vector<int> unitCount;
  std::map<TechEra, std::vector<Technology>> infantryTechs;
  std::map<TechEra, std::vector<Technology>> armorTechs;
  std::vector<TankVariant> tankVariants;
  std::vector<DivisionTemplate> divisionTemplates;
  std::vector<Division> divisions;
  // airforce
  int totalAirStrength;
  std::map<TechEra, std::vector<Technology>> airTechs;
  std::vector<PlaneVariant> planeVariants;
  std::vector<AirWing> airWings;
  std::vector<std::shared_ptr<AirBase>> airBases;
  bool addAirBase(int level);

  // industry
  std::map<TechEra, std::vector<Technology>> industryElectronicTechs;
  int civilianIndustry = 0;
  int armsFactories = 0;
  int dockyards = 0;
  int researchSlots = 0;

  bool hasTech(const std::string &techname) const;

  std::string exportLine() const;
  void importLine(const std::vector<std::string> &tokens) override;

  template <class Archive>
  void serialize(Archive &ar, const unsigned int /*version*/);
};
} // namespace Rpx::Hoi4

BOOST_CLASS_EXPORT_KEY(Rpx::Hoi4::Hoi4Country)
