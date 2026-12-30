#include "hoi4/Hoi4CountryGen.h"
#include "countries/CountryRanking.h"
#include "hoi4/Hoi4MilitaryAdvisors.h"
#include "namegeneration/NameGenerator.h"

namespace Rpx::Hoi4 {

Arda::Utils::Ideology
ideologyFromGovernment(Arda::Simulation::GovernmentForm government) {
  using Arda::Simulation::GovernmentForm;
  switch (government) {
  case GovernmentForm::CommunistState:
    return Arda::Utils::Ideology::COMMUNISM;
  case GovernmentForm::FascistState:
    return Arda::Utils::Ideology::FASCISM;
  case GovernmentForm::AristocraticRepublic:
  case GovernmentForm::OligarchicRepublic:
  case GovernmentForm::ConstitutionalRepublic:
  case GovernmentForm::ParliamentaryRepublic:
  case GovernmentForm::DirectDemocracy:
    return Arda::Utils::Ideology::DEMOCRATIC;
  default:
    return Arda::Utils::Ideology::NEUTRALITY;
  }
}

void setSimulationParties(
    Rpx::Hoi4::Hoi4Country &country,
    const Arda::Simulation::SimulationPolityExport &polityExport) {
  const auto &polity = polityExport.polity;
  const auto central = std::clamp(polity.politicalPower[0], 0.0, 1.0);
  const auto nobility = std::clamp(polity.politicalPower[1], 0.0, 1.0);
  const auto religious = std::clamp(polity.politicalPower[2], 0.0, 1.0);
  const auto people = std::clamp(polity.politicalPower[3], 0.0, 1.0);
  const auto military = std::clamp(polity.militaryInfluence, 0.0, 1.0);
  const auto partyControl = std::clamp(polity.partyControl, 0.0, 1.0);

  std::array<double, 4> scores{central + military, people,
                               people * (0.5 + partyControl),
                               nobility + religious + central * 0.5};
  const auto ideology = ideologyFromGovernment(polity.governmentForm);
  const auto dominantParty = ideology == Arda::Utils::Ideology::FASCISM      ? 0
                             : ideology == Arda::Utils::Ideology::DEMOCRATIC ? 1
                             : ideology == Arda::Utils::Ideology::COMMUNISM ? 2
                                                                            : 3;
  scores[dominantParty] += 1.0;

  const auto total = std::accumulate(scores.begin(), scores.end(), 0.0);
  if (total <= 0.0) {
    country.parties = {0, 0, 0, 100};
    return;
  }
  int assigned = 0;
  for (std::size_t index = 0; index < scores.size(); ++index) {
    country.parties[index] = static_cast<int>(scores[index] / total * 100.0);
    assigned += country.parties[index];
  }
  country.parties[dominantParty] += 100 - assigned;
}

void assignStartingLaws(Hoi4Country &country) {
  using namespace Arda::Utils;
  std::vector<std::string> conscriptionOptions, economyOptions, tradeOptions;
  switch (country.ideology) {
  case Ideology::FASCISM:
    conscriptionOptions = {"limited_conscription", "extensive_conscription"};
    economyOptions = {"low_economic_mobilisation",
                      "partial_economic_mobilisation"};
    tradeOptions = {"limited_exports", "autarkic_economy"};
    break;
  case Ideology::COMMUNISM:
    conscriptionOptions = {"disarmed_nation", "volunteer_only",
                           "limited_conscription", "extensive_conscription"};
    economyOptions = {"civilian_economy", "low_economic_mobilisation",
                      "partial_economic_mobilisation"};
    tradeOptions = {"autarkic_economy", "closed_economy"};
    break;
  case Ideology::DEMOCRATIC:
    conscriptionOptions = {"disarmed_nation", "volunteer_only",
                           "limited_conscription"};
    economyOptions = {"civilian_economy", "low_economic_mobilisation"};
    tradeOptions = {"free_trade", "export_focus", "limited_exports"};
    break;
  default:
    conscriptionOptions = {"volunteer_only", "limited_conscription"};
    economyOptions = {"civilian_economy", "low_economic_mobilisation"};
    tradeOptions = {"export_focus", "limited_exports", "autarkic_economy"};
    break;
  }
  country.conscriptionLaw =
      Fwg::Utils::Random::selectRandom(conscriptionOptions);
  country.economyLaw = Fwg::Utils::Random::selectRandom(economyOptions);
  country.tradeLaw = Fwg::Utils::Random::selectRandom(tradeOptions);
  if (country.rank == Arda::Rank::GreatPower) {
    if (country.ideology != Ideology::COMMUNISM &&
        country.ideology != Ideology::FASCISM && RandNum::getRandom(0, 1))
      country.conscriptionLaw = "limited_conscription";
    if (RandNum::getRandom(0, 1))
      country.economyLaw = "partial_economic_mobilisation";
  }
}

Arda::Utils::Ideology selectPartyIdeology(const std::array<int, 4> &parties,
                                          bool runnerUp) {
  using Arda::Utils::Ideology;
  const std::array<Ideology, 4> ideologies{
      Ideology::FASCISM, Ideology::DEMOCRATIC, Ideology::COMMUNISM,
      Ideology::NEUTRALITY};
  std::array<int, 4> order{0, 1, 2, 3};
  std::stable_sort(order.begin(), order.end(),
                   [&](int a, int b) { return parties[a] > parties[b]; });
  return ideologies[order[runnerUp ? 1 : 0]];
}
void assignAppearance(Hoi4Country &country) {
  const auto culture = country.getPrimaryCulture();
  country.gfxCulture = "asian";
  if (!culture)
    return;
  switch (culture->visualType) {
  case Arda::VisualType::AFRICAN:
    country.gfxCulture = "african";
    break;
  case Arda::VisualType::ARABIC:
    country.gfxCulture = "middle_eastern";
    break;
  case Arda::VisualType::SOUTH_AMERICAN:
    country.gfxCulture = "southamerican";
    break;
  case Arda::VisualType::CAUCASIAN:
    country.gfxCulture =
        Fwg::Utils::Random::selectRandom(std::vector<std::string>{
            "western_european", "eastern_european", "commonwealth"});
    break;
  default:
    break;
  }
}
void applyPoliticalDetails(Hoi4Country &country,
                           Arda::Utils::Ideology previousIdeology,
                           const Arda::Names::NameData &names) {
  using Arda::Utils::Ideology;
  if (country.ideology != previousIdeology)
    country.flag = Arda::Gfx::Flag(82, 52, country.ideology);
  country.allowElections =
      country.ideology == Ideology::DEMOCRATIC ||
      (country.ideology == Ideology::NEUTRALITY && RandNum::getRandom(0, 1));
  country.lastElection = std::to_string(RandNum::getRandom(
                             country.allowElections ? 1932 : 1880, 1935)) +
                         "." + std::to_string(RandNum::getRandom(1, 12)) + "." +
                         std::to_string(RandNum::getRandom(1, 28));
  assignStartingLaws(country);
  country.fullName =
      names.ideologyNames.contains(country.ideology)
          ? NameGeneration::modifyWithIdeology(country.ideology, country.name,
                                               country.adjective, names)
          : country.name;
}
void distributeVictoryPoints(
    Hoi4Data &modData,
    std::vector<std::shared_ptr<Arda::ArdaProvince>> &ardaProvinces) {
  Fwg::Utils::Logging::logLine("Distributing victory points");
  double baseVPs = 10000;
  double assignedVPs = 0;
  for (auto country : modData.hoi4Countries) {

    if (!country->ownedRegions.size())
      continue;
    for (auto &region : country->hoi4Regions) {
      if (!region->isLand() ||
          region->topographyTypes.count(
              Arda::Civilization::TopographyType::WASTELAND))
        continue;
      region->victoryPointsMap.clear();
      for (auto province : region->ardaProvinces) {
        province->victoryPoint = nullptr;
      }
      region->totalVictoryPoints = std::max<int>(
          static_cast<int>(region->relativeImportance * baseVPs), 1);
      std::map<int, double> provinceImportance;
      // also a map of province to std::vector locations
      std::map<int, std::vector<std::shared_ptr<Fwg::Civilization::Location>>>
          provinceLocations;

      double totalImportance = 0;
      for (auto &location : region->locations) {
        if (location->type != Fwg::Civilization::LocationType::City &&
            location->type != Fwg::Civilization::LocationType::Port)
          continue;
        provinceImportance[location->provinceID] += location->importance;
        provinceLocations[location->provinceID].push_back(location);
        totalImportance += location->importance;
      }
      // now distribute the victory points according to province importance
      for (auto &province : provinceImportance) {
        auto vps = (int)(province.second / totalImportance *
                         region->totalVictoryPoints);
        Arda::VictoryPoint vp{vps};
        // find the most significant location in this province, with a custom
        // comparator using the location importance
        auto mostImportantLocation =
            std::max_element(provinceLocations[province.first].begin(),
                             provinceLocations[province.first].end(),
                             [](const auto &l, const auto &r) {
                               return l->importance < r->importance;
                             });
        vp.location = *mostImportantLocation;
        vp.position = vp.location->position;
        if (vps > 0) {
          region->victoryPointsMap[province.first] =
              std::make_shared<Arda::VictoryPoint>(vp);
          // assign the victory point to the province as well
          ardaProvinces.at(province.first)->victoryPoint =
              region->victoryPointsMap[province.first];
          assignedVPs += region->victoryPointsMap[province.first]->amount;
        }
      }
    }
  }
}

void generateCharacters(Hoi4Data &modData) {
  std::map<Arda::Utils::Ideology, std::vector<std::string>> leaderTraits = {
      {Arda::Utils::Ideology::NONE,
       {"headstrong", "humble", "inexperienced_monarch",
        "socialite_connections", "staunch_constitutionalist", "gentle_scholar",
        "the_statist", "the_academic"}},
      {Arda::Utils::Ideology::NEUTRALITY,
       {"headstrong",
        "humble",
        "inexperienced_monarch",
        "socialite_connections",
        "staunch_constitutionalist",
        "celebrity_junta_leader",
        "he_who_bears_the_throne",
        "conservative_grandee",
        "famous_aviator",
        "first_lady",
        "rearmer",
        "staunch_aristocrat",
        "autocratic_archbishop",
        "royal_dictator",
        "right_industrialist",
        "national_determinist",
        "noble_beurocrat",
        "veteran_anti_bolshevik",
        "agricultural_capitalist",
        "agricultural_nationalist",
        "democratic_crusader"}},
      {Arda::Utils::Ideology::FASCISM,
       {"autocratic_imperialist", "collaborator_king", "generallissimo",
        "inexperienced_imperialist", "spirit_of_genghis", "warmonger",
        "the_young_magnate", "polemarch", "celebrity_junta_leader",
        "falangist_militarist", "subservient_ultranationalist",
        "vapsid_economist", "militant_minister", "dictator"}},
      {Arda::Utils::Ideology::COMMUNISM,
       {"political_dancer", "indomitable_perseverance",
        "mastermind_code_cracker", "polemarch", "reluctant_stalinist",
        "socialist_autocrat", "leftist_independent", "devoted_marxist",
        "anti_bolshevik_leftist", "leftist_intellectual", "leftist_legionary",
        "patriotic_socialist", "marxist_fundamentalist", "socialist_justice",
        "revolutionary_poet"}},
      {Arda::Utils::Ideology::DEMOCRATIC,
       {"conservative_grandee", "famous_aviator", "first_lady", "rearmer",
        "staunch_constitutionalist", "the_banker", "the_young_magnate",
        "liberal_democratic_paragon", "leftist_independent",
        "leftist_legionary", "veteran_minister"}}};

  std::map<Arda::Utils::Ideology, std::vector<std::string>> advisorTraits = {
      {Arda::Utils::Ideology::NONE,
       {"headstrong", "humble", "socialite_connections",
        "staunch_constitutionalist", "gentle_scholar", "the_statist",
        "the_academic"}},
      {Arda::Utils::Ideology::NEUTRALITY,
       {"headstrong", "humble", "socialite_connections",
        "staunch_constitutionalist", "gentle_scholar", "the_statist",
        "the_academic", "celebrity_junta_leader", "right_industrialist",
        "national_determinist", "noble_beurocrat", "veteran_anti_bolshevik",
        "agricultural_capitalist", "agricultural_nationalist"}},
      {Arda::Utils::Ideology::FASCISM,
       {"autocratic_imperialist", "collaborator_king", "generallissimo",
        "inexperienced_imperialist", "spirit_of_genghis", "warmonger",
        "the_young_magnate", "polemarch", "celebrity_junta_leader",
        "subservient_ultranationalist", "vapsid_economist",
        "militant_minister"}},
      {Arda::Utils::Ideology::COMMUNISM,
       {"political_dancer", "indomitable_perseverance",
        "mastermind_code_cracker", "polemarch", "reluctant_stalinist",
        "leftist_independent", "devoted_marxist", "anti_bolshevik_leftist",
        "leftist_intellectual", "patriotic_socialist", "marxist_fundamentalist",
        "socialist_justice", "revolutionary_poet"}},
      {Arda::Utils::Ideology::DEMOCRATIC,
       {"conservative_grandee", "first_lady", "rearmer",
        "staunch_constitutionalist", "the_banker", "the_young_magnate",
        "gentle_scholar", "the_statist", "the_academic",
        "liberal_democratic_paragon", "leftist_legionary", "veteran_minister",
        "democratic_crusader"}}};

  const auto militaryRules = loadMilitaryAdvisorRules(
      Fwg::Cfg::Values().resourcePath + "hoi4/advisor_ai/military");
  std::vector<std::string> theoristTraits = {
      "military_theorist", "naval_theorist", "air_warfare_theorist"};

  std::map<std::string, std::vector<std::string>> politicalAdvisorPortraits = {
      {"african",
       {"GFX_Portrait_Africa_Generic_1_small",
        "GFX_Portrait_South_Africa_Political_Leader_Generic_2_small",
        "GFX_Portrait_South_Africa_Political_Leader_Generic_small"}},
      {"asian",
       {"GFX_Portrait_Asia_Generic_1_small",
        "GFX_Portrait_Asia_Generic_2_small",
        "GFX_Portrait_Asia_Generic_3_small"}},
      {"western_european",
       {"GFX_Portrait_Europe_Generic_1_small",
        "GFX_Portrait_Europe_Generic_2_small",
        "GFX_Portrait_Europe_Generic_3_small"}},
      {"commonwealth",
       {"GFX_Portrait_Europe_Generic_1_small",
        "GFX_Portrait_Europe_Generic_2_small",
        "GFX_Portrait_Europe_Generic_3_small"}},
      {"eastern_european",
       {"GFX_Portrait_Europe_Generic_1_small",
        "GFX_Portrait_Europe_Generic_2_small",
        "GFX_Portrait_Europe_Generic_3_small"}},
      {"middle_eastern",
       {"GFX_Portrait_Arabia_Generic_1_small",
        "GFX_Portrait_Arabia_Generic_2_small",
        "GFX_Portrait_Arabia_Generic_3_small"}},
      {"southamerican",
       {"GFX_Portrait_South_America_Generic_1_small",
        "GFX_Portrait_South_America_Generic_2_small",
        "GFX_Portrait_South_America_Generic_3_small"}},

  };

  Fwg::Utils::Logging::logLine("Hoi4: Generating characters");
  for (auto &country : modData.hoi4Countries) {
    if (!country->ownedRegions.size())
      continue;
    country->characters.clear();
    const auto militaryRoster = militaryAdvisorRoster(
        militaryRules, country->tag, static_cast<uint64_t>(RandNum::seed()));
    size_t militaryBatch = 0;
    auto militaryTraits = [&](const std::string &slot, size_t count) {
      const auto &roster = militaryRoster.at(slot);
      const auto begin = roster.begin() + militaryBatch * count;
      return std::vector<std::string>(begin, begin + count);
    };
    // per country, we want to avoid duplicate names
    std::set<std::string> usedNames;
    // we want of every ideology: Neutral, Fascist, Communist, Democratic
    std::vector<Arda::Utils::Ideology> ideologies = {
        Arda::Utils::Ideology::NEUTRALITY, Arda::Utils::Ideology::FASCISM,
        Arda::Utils::Ideology::COMMUNISM, Arda::Utils::Ideology::DEMOCRATIC};

    auto createCharacter = [&](Arda::Type type, Arda::Utils::Ideology ideology,
                               const std::vector<std::string> &traits,
                               int count, bool ordered = false) {
      for (int i = 0; i < count; i++) {
        Arda::Character character;
        character.gender = Arda::Gender::Male;
        int nameAttempts = 0;
        do {
          auto primaryCulture = country->getPrimaryCulture();
          if (!primaryCulture || !primaryCulture->language) {
            Fwg::Utils::Logging::logLine(
                "Warning: Country " + country->name +
                " has no primary culture, cannot generate character names");
            character.name = "John";
            character.surname =
                "Doe " + std::to_string(country->characters.size());
          } else {
            character.name =
                primaryCulture->language
                    ->getRandomCapitalisedWordFromVocabulary("MaleNames");
            character.surname =
                primaryCulture->language
                    ->getRandomCapitalisedWordFromVocabulary("Surnames");
          }

          if (++nameAttempts >= 32)
            character.surname +=
                " " + std::to_string(country->characters.size());
        } while (usedNames.find(character.name + " " + character.surname) !=
                 usedNames.end());

        usedNames.insert(character.name + " " + character.surname);
        character.ideology = ideology;
        character.type = type;
        if (character.type == Arda::Type::Politician) {
          // for politicians, we want to assign a portrait according to the
          // country's primary culture
          auto gfxCulture = country->gfxCulture;
          auto portraits = politicalAdvisorPortraits.at(gfxCulture);
          character.portraitPath = Fwg::Utils::Random::selectRandom(portraits);
        }
        if (traits.size()) {
          const auto trait =
              ordered ? traits.at(i) : Fwg::Utils::Random::selectRandom(traits);
          character.traits.push_back(trait);
        }
        country->characters.push_back(character);
      }
    };

    for (const auto &ideology : ideologies) {
      // 1 country leader
      createCharacter(Arda::Type::Leader, ideology, leaderTraits[ideology], 1);

      // 6 Politicians
      createCharacter(Arda::Type::Politician, ideology, advisorTraits[ideology],
                      6);

      // 4 Command Generals
      createCharacter(Arda::Type::ArmyChief, ideology,
                      militaryTraits("army_chief", 4), 4, true);

      // 2 Command Admirals
      createCharacter(Arda::Type::NavyChief, ideology,
                      militaryTraits("navy_chief", 2), 2, true);

      // 2 Airforce Chiefs
      createCharacter(Arda::Type::AirForceChief, ideology,
                      militaryTraits("air_chief", 2), 2, true);

      // 6 High Command
      createCharacter(Arda::Type::HighCommand, ideology,
                      militaryTraits("high_command", 6), 6, true);

      // 2 Generals
      createCharacter(Arda::Type::ArmyGeneral, ideology, {}, 0);

      // 2 Admirals
      createCharacter(Arda::Type::FleetAdmiral, ideology, {}, 0);
      ++militaryBatch;
    }

    for (const auto &trait : theoristTraits)
      createCharacter(Arda::Type::Theorist, Arda::Utils::Ideology::NEUTRALITY,
                      {trait}, 1);
    int generals = 2, marshals = 1;
    switch (country->rank) {
    case Arda::Rank::GreatPower:
      generals = 12;
      marshals = 3;
      break;
    case Arda::Rank::SecondaryPower:
      generals = 8;
      marshals = 2;
      break;
    case Arda::Rank::RegionalPower:
      generals = 5;
      break;
    case Arda::Rank::LocalPower:
      generals = 3;
      break;
    default:
      break;
    }
    const auto firstCommander = country->characters.size();
    createCharacter(Arda::Type::ArmyGeneral, country->ideology, {}, generals);
    createCharacter(Arda::Type::FieldMarshal, country->ideology, {}, marshals);
    const std::map<std::string, std::string> portraitCultures = {
        {"african", "Africa"},
        {"asian", "Asia"},
        {"middle_eastern", "Arabia"},
        {"southamerican", "South_America"}};
    auto culture = portraitCultures.find(country->gfxCulture);
    const auto portraitCulture =
        culture == portraitCultures.end() ? "Europe" : culture->second;
    for (auto i = firstCommander; i < country->characters.size(); ++i) {
      auto &character = country->characters[i];
      character.skill =
          Fwg::Utils::Random::selectRandom(std::vector<int>{1, 2, 3}) +
          (character.type == Arda::Type::FieldMarshal ? 1 : 0);
      for (int point = 0; point < 3 * (character.skill - 1); ++point) {
        auto index =
            Fwg::Utils::Random::selectRandom(std::vector<int>{0, 1, 2, 3});
        int *skills[] = {&character.attackSkill, &character.defenseSkill,
                         &character.planningSkill, &character.logisticsSkill};
        ++*skills[index];
      }
      if (Fwg::Utils::Random::selectRandom(std::vector<int>{0, 1}))
        character.traits.push_back(Fwg::Utils::Random::selectRandom(
            std::vector<std::string>{"old_guard", "career_officer",
                                     "trait_cautious", "trait_reckless"}));
      character.portraitPath =
          "GFX_Portrait_" + std::string(portraitCulture) + "_Generic_land_" +
          std::to_string(
              Fwg::Utils::Random::selectRandom(std::vector<int>{1, 2, 3}));
    }
  }
}

void generateFocusTrees(Hoi4Data &modData, const std::string &directory) {
  Hoi4::FocusGen::generateFocusFiles(modData.hoi4Countries, directory);
}

void generateRandomDecisions(
    Hoi4Data &modData,
    std::vector<std::shared_ptr<Arda::ArdaRegion>> &ardaRegions) {
  Hoi4::DecisionGen::generateDecisions(modData.decisionData, ardaRegions);
}

void evaluateCountryStrength(Hoi4Data &modData, Hoi4Stats &stats,
                             Arda::ArdaData &ardaData) {
  Fwg::Utils::Logging::logLine("HOI4: Evaluating Country Strength");
  stats.militaryIndustry = stats.civilianIndustry = stats.navalIndustry = 0;
  for (const auto &state : modData.hoi4States) {
    stats.militaryIndustry += state->armsFactories;
    stats.civilianIndustry += state->civilianFactories;
    stats.navalIndustry += state->dockyards;
  }
  stats.totalWorldIndustry = 0;

  for (auto &country : modData.hoi4Countries) {

    country->evaluateTechnologyLevel();
    country->evaluateProperties();
    country->capitalRegionID = 0;
    country->civilianIndustry = 0;
    country->dockyards = 0;
    country->armsFactories = 0;
    auto totalIndustry = 0.0;
    auto totalPop = 0.0;
    for (auto &ownedRegion : country->hoi4Regions) {
      country->civilianIndustry += ownedRegion->civilianFactories;
      country->dockyards += ownedRegion->dockyards;
      country->armsFactories += ownedRegion->armsFactories;

      totalIndustry += ownedRegion->civilianFactories + ownedRegion->dockyards +
                       ownedRegion->armsFactories;
      totalPop += ownedRegion->totalPopulation;
    }
    // always make the most important location the capital
    country->selectCapital();
    country->importanceScore = totalIndustry + totalPop / 1'000'000.0;
    // global
    stats.totalWorldIndustry += (int)totalIndustry;
  }

  const int deployed = static_cast<int>(std::count_if(
      modData.hoi4Countries.begin(), modData.hoi4Countries.end(),
      [](const auto &country) { return !country->ownedRegions.empty(); }));
  int numMajorPowers = std::min(deployed / 10, 8);
  int numSecondaryPowers = std::min(deployed / 10, 8);
  int numRegionalPowers = deployed / 6;
  int numLocalPowers = deployed / 6;
  std::vector<std::shared_ptr<Arda::Country>> rankedCountries(
      modData.hoi4Countries.begin(), modData.hoi4Countries.end());
  auto ranking = Arda::Countries::assignCountryRanks(
      rankedCountries, numMajorPowers, numSecondaryPowers, numRegionalPowers,
      numLocalPowers);
  ardaData.countryImportanceScores = std::move(ranking.scores);
  ardaData.countriesByRank = std::move(ranking.byRank);
  modData.bookmarkCountries.clear();
  for (const auto &country : ranking.ordered)
    if (!country->ownedRegions.empty())
      modData.bookmarkCountries.push_back(
          std::static_pointer_cast<Hoi4Country>(country));
  if (modData.bookmarkCountries.size() > 14)
    modData.bookmarkCountries.resize(14);
}
} // namespace Rpx::Hoi4
