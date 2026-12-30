#include "hoi4/Hoi4Country.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace Rpx::Hoi4 {
Hoi4Country::Hoi4Country() : Arda::Country() {}
Hoi4Country::Hoi4Country(std::string tag, int ID, std::string name,
                         std::string adjective, Arda::Gfx::Flag flag)
    : Arda::Country(tag, ID, name, adjective, flag) {}

Hoi4Country::Hoi4Country(Country &c,
                         std::vector<std::shared_ptr<Hoi4::Region>> &hoi4Region)
    : Country(c), allowElections{true}, parties{25, 25, 25, 25} {}

Hoi4Country::~Hoi4Country() {}
void Hoi4Country::normalisePartyPopularities() {
  std::int64_t total = 0;
  for (const int value : parties) {
    if (value < 0)
      throw std::invalid_argument("Party popularity must be non-negative");
    total += value;
  }
  if (total == 0) {
    parties.fill(25);
    return;
  }
  std::array<int, 4> normalised{};
  std::array<std::int64_t, 4> remainders{};
  std::array<std::size_t, 4> order{0, 1, 2, 3};
  int assigned = 0;
  for (std::size_t i = 0; i < parties.size(); ++i) {
    const std::int64_t scaled = static_cast<std::int64_t>(parties[i]) * 100;
    normalised[i] = static_cast<int>(scaled / total);
    remainders[i] = scaled % total;
    assigned += normalised[i];
  }
  std::stable_sort(order.begin(), order.end(), [&](auto a, auto b) {
    return remainders[a] > remainders[b];
  });
  for (int i = 0; i < 100 - assigned; ++i)
    ++normalised[order[i]];
  parties = normalised;
}

void Hoi4Country::generateNamePools() {
  maleNamePool.clear();
  femaleNamePool.clear();
  surnamePool.clear();
  const double population = getTotalPopulation();
  if (ownedRegions.empty() || population <= 0)
    return;
  std::vector<std::pair<std::shared_ptr<Arda::Culture>, double>> shares(
      cultures.begin(), cultures.end());
  std::erase_if(shares, [](const auto &entry) {
    return !entry.first || !entry.first->language ||
           !std::isfinite(entry.second) || entry.second <= 0;
  });
  std::sort(shares.begin(), shares.end(), [](const auto &a, const auto &b) {
    if (a.second != b.second)
      return a.second > b.second;
    if (a.first->name != b.first->name)
      return a.first->name < b.first->name;
    return a.first->colour.toString() < b.first->colour.toString();
  });
  for (const auto &[culture, amount] : shares) {
    const int count = static_cast<int>(std::min(amount / population, 1.0) * 10);
    auto append = [&](std::string &pool, const char *category) {
      for (int i = 0; i < count; ++i)
        pool += "\"" +
                culture->language->getRandomCapitalisedWordFromVocabulary(
                    category) +
                "\" ";
    };
    append(maleNamePool, "MaleNames");
    append(femaleNamePool, "FemaleNames");
    append(surnamePool, "Surnames");
  }
}

bool Hoi4Country::addAirBase(int level) {
  if (level <= 0)
    return false;
  std::vector<std::shared_ptr<Region>> eligible;
  double total = 0;
  for (const auto &region : hoi4Regions) {
    if (region->airfieldSuitability == 0)
      continue;
    if (region->airBase && region->airBase->level >= 10)
      continue;
    if (std::none_of(region->buildings.begin(), region->buildings.end(),
                     [](const auto &b) { return b.name == "air_base"; }))
      continue;
    eligible.push_back(region);
    // Sites with unknown suitability retain a neutral allocation weight.
    total +=
        region->airfieldSuitability > 0 ? region->airfieldSuitability : 1.0;
  }
  if (eligible.empty())
    return false;
  double choice = RandNum::getRandom(0.0, total);
  auto region = eligible.back();
  for (auto &candidate : eligible)
    if ((choice -= candidate->airfieldSuitability > 0
                       ? candidate->airfieldSuitability
                       : 1.0) <= 0) {
      region = candidate;
      break;
    }
  if (!region->airBase) {
    region->airBase = std::make_shared<AirBase>();
    region->airBase->level = std::min(level, 10);
  } else {
    region->airBase->level += std::min(level, 10 - region->airBase->level);
  }
  region->airBase->regionID = region->ID;
  for (const auto &building : region->buildings)
    if (building.name == "air_base") {
      region->airBase->provinceID = building.provinceID;
      break;
    }
  if (std::find(airBases.begin(), airBases.end(), region->airBase) ==
      airBases.end())
    airBases.push_back(region->airBase);
  return true;
}
bool Hoi4Country::hasTech(const std::string &techname) const {
  // check all the different tech maps for the tech.
  // this is horribly inefficient, use sparingly
  auto checkTechMap =
      [&](const std::map<TechEra, std::vector<Technology>> &techMap) {
        for (const auto &techera : techMap) {
          for (const auto &tech : techera.second) {
            if (tech.name == techname) {
              return true;
            }
          }
        }
        return false;
      };

  // Check all the different tech maps for the tech
  return checkTechMap(infantryTechs) || checkTechMap(armorTechs) ||
         checkTechMap(navyTechs) || checkTechMap(industryElectronicTechs) ||
         checkTechMap(airTechs);
}

std::string Hoi4Country::exportLine() const {
  auto base = Arda::Country::exportLine();
  base += fullName + ";";
  base += Arda::Utils::ideologyToString.at(ideology) + ";";
  base += std::to_string(allowElections) + ";";
  base += std::to_string(parties[0]) + ";";
  base += std::to_string(parties[1]) + ";";
  base += std::to_string(parties[2]) + ";";
  base += std::to_string(parties[3]) + ";";
  base += lastElection + ";";
  base += std::to_string(warSupport) + ";";
  base += std::to_string(stability) + ";";
  base += std::to_string(convoyAmount) + ";";
  base += std::to_string(researchSlots) + ";";
  return base;
}

void Hoi4Country::importLine(const std::vector<std::string> &tokens) {
  const auto provided = [&](unsigned index) {
    return index < tokens.size() && !tokens[index].empty();
  };
  const auto number = [&](unsigned index, int limit) {
    size_t parsed = 0;
    const int value = std::stoi(tokens[index], &parsed);
    if (parsed != tokens[index].size() || value < 0 || value > limit)
      throw std::invalid_argument("Invalid HOI4 country mapping number");
    return value;
  };
  int total = 0;
  unsigned suppliedParties = 0;
  for (unsigned index = 9; index <= 12; ++index) {
    if (provided(index)) {
      total += number(index, 100);
      ++suppliedParties;
    }
  }
  if (total > 100 || (suppliedParties == 4 && total != 100))
    throw std::invalid_argument("Imported party popularity must total 100");
  if (provided(6))
    fullName = tokens[6];

  if (provided(7)) {
    const auto ideologyEntry = Arda::Utils::stringToIdeology.find(tokens[7]);
    if (ideologyEntry == Arda::Utils::stringToIdeology.end())
      throw std::invalid_argument("Unknown HOI4 ideology");
    this->ideology = ideologyEntry->second;
  }

  if (provided(8))
    allowElections = number(8, 1) != 0;
  for (unsigned index = 0; index < parties.size(); ++index) {
    if (provided(9 + index))
      parties[index] = number(9 + index, 100);
  }
  if (provided(13))
    lastElection = tokens[13];
  if (provided(14))
    warSupport = number(14, 100);
  if (provided(15))
    stability = number(15, 100);
  if (provided(16))
    convoyAmount = number(16, std::numeric_limits<int>::max());
  if (provided(17))
    researchSlots = number(17, std::numeric_limits<int>::max());
  for (unsigned index = 6; index <= 17; ++index)
    if (provided(index))
      importedCountryFields |= 1u << index;
}

template <class Archive>
void Hoi4Country::serialize(Archive &ar, const unsigned int /*version*/) {
  ar &boost::serialization::base_object<Arda::Country>(*this);
  ar & maleNamePool & femaleNamePool & surnamePool;
  ar & detailsInitialized & politicsInitialized;
  ar & importedCountryFields & authoredPolitics & authoredAppearance;
  ar & forceStrengthOverrides & researchSlotOverride & militaryUpdates;
  ar & fullName & gfxCulture & allowElections & parties & lastElection &
      warSupport & stability;
  ar & conscriptionLaw & economyLaw & tradeLaw;
  ar & faction;
  ar & victoryPoints;
  ar & hoi4Regions;
  ar & focusTree & ideas;
  ar & companies;
  ar & totalNavyStrength;
  auto writeEnumMap = [&](auto &m) {
    uint64_t sz = m.size();
    ar & sz;
    for (auto &[k, v] : m) {
      ar & k;
      ar & v;
    }
  };
  auto readEnumMap = [&](auto &m) {
    uint64_t sz;
    ar & sz;
    m.clear();
    for (uint64_t i = 0; i < sz; ++i) {
      std::decay_t<decltype(m.begin()->first)> k{};
      decltype(m.begin()->second) v;
      ar & k;
      ar & v;
      m.emplace(std::move(k), std::move(v));
    }
  };
  if constexpr (Archive::is_saving::value) {
    writeEnumMap(hullTech);
    writeEnumMap(navyTechs);
    writeEnumMap(shipClasses);
    writeEnumMap(infantryTechs);
    writeEnumMap(armorTechs);
    writeEnumMap(airTechs);
    writeEnumMap(industryElectronicTechs);
  } else {
    readEnumMap(hullTech);
    readEnumMap(navyTechs);
    readEnumMap(shipClasses);
    readEnumMap(infantryTechs);
    readEnumMap(armorTechs);
    readEnumMap(airTechs);
    readEnumMap(industryElectronicTechs);
  }
  ar & ships;
  ar & fleets & convoyAmount;
  ar & totalArmyStrength & units & unitCount;
  ar & tankVariants & divisionTemplates & divisions;
  ar & totalAirStrength;
  ar & planeVariants & airWings;
  ar & airBases;
  ar & civilianIndustry & armsFactories & dockyards & researchSlots;
}
} // namespace Rpx::Hoi4

BOOST_CLASS_EXPORT_IMPLEMENT(Rpx::Hoi4::Hoi4Country)
template void
Rpx::Hoi4::Hoi4Country::serialize(boost::archive::binary_oarchive &,
                                  unsigned int);
template void
Rpx::Hoi4::Hoi4Country::serialize(boost::archive::binary_iarchive &,
                                  unsigned int);
