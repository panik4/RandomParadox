#include "hoi4/Hoi4Parsing.h"
#include "hoi4/Hoi4MilitaryAdvisors.h"
#include "hoi4/Hoi4Weather.h"
#include <regex>
using namespace Fwg;
namespace Logging = Fwg::Utils::Logging;
namespace pU = Fwg::Parsing;
namespace Rpx::Hoi4::Parsing {
namespace Writing {
namespace Detail {
void localisationWrite(const std::string &templatepath,
                       const std::string &content, bool utf8) {

  const std::vector<std::string> locPaths = {
      "braz_por", "english", "french",  "german",       "japanese",
      "korean",   "polish",  "russian", "simp_chinese", "spanish"};

  for (auto locPath : locPaths) {
    auto dedicatedPath = templatepath;
    auto dedicatedContent = content;
    pU::replaceOccurences(dedicatedPath, "language", locPath);
    pU::replaceOccurences(dedicatedContent, "l_language", "l_" + locPath);

    pU::writeFile(dedicatedPath, dedicatedContent, utf8);
  }
}
} // namespace Detail

namespace Map {
static void adjValidated(const std::string &path, const Fwg::Areas::AreaData &areas) {
  const auto &graph = Fwg::Areas::Crossings::provinceCrossings(areas);
  if (!graph.provincesAvailable)
    throw std::runtime_error("Resolve land crossings before HOI4 export");
  Fwg::Areas::Crossings::validate(areas);
  std::vector<int> owners(graph.width * graph.height, -1);
  for (const auto &province : areas.provinces)
    for (int pixel : province->pixels)
      owners.at(pixel) = province->ID;
  std::string content = "From;To;Type;Through;start_x;start_y;stop_x;stop_y;"
                        "adjacency_rule_name;Comment\n";
  for (const auto &resolved :
       Fwg::Areas::Crossings::selectedProvinceConnections(areas)) {
    const auto &c = graph.candidates.at(resolved.candidate);
    if (c.route.size() < 3)
      throw std::runtime_error("Crossing has no water route");
    for (size_t i = 1; i + 1 < c.route.size(); ++i) {
      const int owner = owners.at(c.route[i]);
      if (owner < 0)
        throw std::runtime_error("Crossing water pixel has no province");
    }
    // Choose one province along the route for initial in-game testing, even
    // when the crossing traverses several water provinces.
    const int through = owners.at(c.route[c.route.size() / 2]);
    auto coordinate = [&](int pixel) {
      // Adjacency endpoints use raster Y directly, unlike several position
      // exports which require a height-minus-Y conversion.
      return std::to_string(pixel % graph.width) + ";" +
             std::to_string(pixel / graph.width);
    };
    content += std::to_string(resolved.sourceProvince + 1) + ";" +
               std::to_string(resolved.targetProvince + 1) + ";sea;" +
               std::to_string(through + 1) + ";" + coordinate(c.sourcePixel) +
               ";" + coordinate(c.targetPixel) + ";;Generated crossing\n";
  }
  content += "-1;-1;;-1;-1;-1;-1;-1;-1\n";
  pU::writeFile(path, content);
}
void adj(const std::string &path, const Fwg::Areas::AreaData &areas) {
  try {
    adjValidated(path, areas);
  } catch (const std::exception &error) {
    if (Fwg::Areas::CrossingConfig::strictValidation)
      throw;
    Logging::logLine("WARNING: HOI4 extra crossings omitted: ", error.what());
    pU::writeFile(path, "From;To;Type;Through;start_x;start_y;stop_x;stop_y;"
                        "adjacency_rule_name;Comment\n"
                        "-1;-1;;-1;-1;-1;-1;-1;-1\n");
  }
}
void adjacencyRules(const std::string &path) {
  Logging::logLine("HOI4 Parser: Map: Writing Adjacency Rules");
  std::string content{""};
  // empty for now
  pU::writeFile(path, content);
}
void ambientObjects(const std::string &path) {
  Logging::logLine("HOI4 Parser: Map: editing ambient objects to ",
                   Fwg::Utils::userFilter(path, Fwg::Cfg::Values().username));
  auto templateContent = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                      "hoi4/map/ambient_object.txt");

  Rpx::Parsing::replaceOccurences(templateContent, "template_yresolution_top",
                                  std::to_string(Cfg::Values().height + 142));
  Rpx::Parsing::replaceOccurences(templateContent, "template_yresolution_logo",
                                  std::to_string(Cfg::Values().height + 82));
  // place in middle of map xres
  Rpx::Parsing::replaceOccurences(templateContent, "template_xpos_logo",
                                  std::to_string(Cfg::Values().width / 2));
  pU::writeFile(path, templateContent);
}

// places building positions
void buildings(const std::string &path,
               const std::vector<std::shared_ptr<Region>> &regions) {
  Logging::logLine("HOI4 Parser: Map: Constructing Factories");
  std::string content;
  for (const auto &region : regions) {
    for (const auto &building : region->buildings) {
      std::vector<std::string> arguments{
          std::to_string(region->ID + 1),
          building.name,
          std::to_string(building.position.x),
          std::to_string(building.position.y),
          std::to_string(building.position.z),
          std::to_string(building.position.rotation),
          std::to_string(building.relativeID ? building.relativeID + 1 : 0)};
      content.append(pU::csvFormat(arguments, ';', false));
    }
  }
  // remove the last newline
  if (!content.empty() && content.back() == '\n') {
    content.pop_back();
  }
  pU::writeFile(path, content);
}

void continents(
    const std::string &path,
    const std::vector<std::shared_ptr<Arda::ArdaContinent>> &continents,
    const std::string &localisationPath) {
  Logging::logLine("HOI4 Parser: Map: Writing Continents");
  // copy continents file from cfg::Values().resourcePath + "/hoi4/map/ to
  // path/map/
  std::string content =
      pU::readFile(Fwg::Cfg::Values().resourcePath + "hoi4/map/continent.txt");
  try {
    std::string continentList;
    for (auto &continent : continents) {
      continentList.append(continent->name + "\n\t");
    }
    pU::replaceOccurences(content, "templateContinents", continentList);
    pU::writeFile(path, content);
  } catch (const std::filesystem::filesystem_error &e) {
    Logging::logLine("HOI4 Parser: Error writing continents.txt: " +
                     std::string(e.what()));
  }
  // read the localisation file  from the gamePath+ "/localisation// to
  // localisation//
  auto continentLocalisation =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/localisation/province_names_l_language.yml");
  // add the continents to the localisation file
  for (auto &continent : continents) {
    continentLocalisation.append(" " + continent->name + ":0 \"" +
                                 continent->name + "\"\n");
    continentLocalisation.append(" " + continent->name + "_adj:0 \"" +
                                 continent->adjective + "\"\n");
  }
  Detail::localisationWrite(localisationPath, continentLocalisation, false);
}

void definition(
    const std::string &path,
    const std::vector<std::shared_ptr<Arda::ArdaProvince>> &provinces) {
  Logging::logLine("HOI4 Parser: Map: Defining Provinces");
  // province id; r value; g value; b value; province type (land/sea/lake);
  // coastal (true/false); terrain (plains/hills/urban/etc. Defined for land or
  // sea provinces in common/terrain); continent (int)
  // 0;0;0;0;land;false;unknown;0

  // terraintypes: ocean, lakes, forest, hills, mountain, plains, urban, jungle,
  // marsh, desert, water_fjords, water_shallow_sea, water_deep_ocean TO DO:
  // properly map terrain types from climate
  std::string content{"0;0;0;0;land;false;unknown;0\n"};
  for (const auto &prov : provinces) {
    auto seaType = prov->isSea() ? "sea" : "land";
    auto coastal = prov->isCoastalToOcean() ? "true" : "false";
    if (prov->isSea()) {
      for (auto prov2 : prov->neighbours) {
        if (!prov2->isSea())
          coastal = "true";
      }
    }
    std::string terraintype;
    if (prov->isSea())
      terraintype = "ocean";
    else
      terraintype = prov->terrainType;
    if (prov->isLake()) {
      terraintype = "lakes";
      seaType = "lake";
    }
    std::vector<std::string> arguments{
        std::to_string(prov->ID + 1),
        std::to_string(prov->colour.getRed()),
        std::to_string(prov->colour.getGreen()),
        std::to_string(prov->colour.getBlue()),
        seaType,
        coastal,
        terraintype,
        std::to_string(prov->isSea() || prov->isLake()
                           ? 0
                           : prov->continent->ID +
                                 1) // 0 is for sea, no continent
    };
    content.append(pU::csvFormat(arguments, ';', false));
  }
  pU::writeFile(path, content);
}

void unitStacks(const std::string &path,
                const std::vector<UnitStackRecord> &records) {
  std::string content;
  for (const auto &record : records) {
    content += pU::csvFormat(
        std::vector<std::string>{
            std::to_string(record.provinceID + 1),
            std::to_string(record.typeIndex), std::to_string(record.x),
            std::to_string(record.y), std::to_string(record.z),
            std::to_string(record.rotation), std::to_string(record.offset)},
        ';', false);
  }
  pU::writeFile(path, content);
}
void strategicRegions(
    const std::string &path,
    const std::vector<std::shared_ptr<Arda::SuperRegion>> &strategicRegions,
    const std::map<std::string, double> &chances,
    bool ignoreValidationFailures) {
  constexpr std::array<int, 12> daysInMonth{30, 27, 30, 29, 30, 29,
                                            30, 30, 29, 30, 29, 30};
  Logging::logLine("HOI4 Parser: Map: Drawing Strategic Regions");
  std::set<int> exportedProvinces;
  for (size_t i = 0; i < strategicRegions.size(); ++i) {
    const auto group =
        std::dynamic_pointer_cast<StrategicRegion>(strategicRegions[i]);
    if (!group || group->ID != i || group->ardaRegions.empty() ||
        group->weatherMonths.size() != 12)
      throw std::runtime_error(
          "Invalid HOI4 strategic region or incomplete monthly weather");
    if (group->areaType == Fwg::Areas::AreaType::Sea) {
      std::vector<int> ownedPixels;
      for (const auto &region : group->ardaRegions) {
        const auto pixels = region->gatherPixels();
        ownedPixels.insert(ownedPixels.end(), pixels.begin(), pixels.end());
      }
      if (!Fwg::Areas::isAreaContiguous(ownedPixels,
                                        Fwg::Cfg::Values().width)) {
        if (!ignoreValidationFailures)
          throw std::runtime_error(
              "Sea strategic region " + std::to_string(group->ID + 1) +
              " is not contiguous (including islands); export is forbidden");
        Logging::logLine(
            "Warning: Ignoring sea strategic region connectivity failure");
      }
    }
    for (const auto &month :
         convertWeather(*group, chances,
                        Fwg::Cfg::Values().climateConfig.deviationFactor)) {
      const auto values = month.values();
      if (!std::all_of(values.begin(), values.end(),
                       [](double value) { return std::isfinite(value); }))
        throw std::runtime_error(
            "Invalid HOI4 strategic region weather values");
    }
    for (const auto &region : group->ardaRegions)
      for (const auto &province : region->provinces)
        if (!province || !exportedProvinces.insert(province->ID).second)
          throw std::runtime_error(
              "Duplicate province in strategic region export");
  }
  auto templateContent = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                      "hoi4/map/strategic_region.txt");
  // first clear target path folder
  Fwg::IO::Utils::clearFilesOfType(path, ".txt");
  const auto templateWeather =
      Rpx::Parsing::getBracketBlock(templateContent, "period");
  for (auto i = 0; i < strategicRegions.size(); i++) {
    auto stratRegion =
        std::dynamic_pointer_cast<StrategicRegion>(strategicRegions[i]);
    const auto weatherMonths =
        convertWeather(*stratRegion, chances,
                       Fwg::Cfg::Values().climateConfig.deviationFactor);
    std::string provString{""};
    for (const auto &region : stratRegion->ardaRegions) {
      for (const auto prov : region->provinces) {
        provString.append(std::to_string(prov->ID + 1));
        provString.append(" ");
      }
    }
    auto content{templateContent};
    Rpx::Parsing::replaceOccurences(content, "templateID",
                                    std::to_string(i + 1));
    Rpx::Parsing::replaceOccurences(content, "template_provinces", provString);

    // weather
    std::string weather{""};
    for (auto mo = 0; mo < 12; mo++) {
      auto month{templateWeather};
      Rpx::Parsing::replaceOccurences(month, "templateDateRange",
                                      "0." + std::to_string(mo) + " " +
                                          std::to_string(daysInMonth[mo]) +
                                          "." + std::to_string(mo));
      if (weatherMonths.size()) {
        Rpx::Parsing::replaceOccurences(
            month, "templateTemperatureRange",
            std::to_string(round((float)weatherMonths[mo].temperatureLow))
                    .substr(0, 5) +
                " " +
                std::to_string(round((float)weatherMonths[mo].temperatureHigh))
                    .substr(0, 5));
        Rpx::Parsing::replaceOccurences(
            month, "templateRainLightChance",
            std::to_string((float)weatherMonths[mo].lightRain));
        Rpx::Parsing::replaceOccurences(
            month, "templateRainHeavyChance",
            std::to_string((float)weatherMonths[mo].heavyRain));
        Rpx::Parsing::replaceOccurences(
            month, "templateMud", std::to_string((float)weatherMonths[mo].mud));
        Rpx::Parsing::replaceOccurences(
            month, "templateBlizzard",
            std::to_string((float)weatherMonths[mo].blizzard));
        Rpx::Parsing::replaceOccurences(
            month, "templateSandStorm",
            std::to_string((float)weatherMonths[mo].sandstorm));
        Rpx::Parsing::replaceOccurences(
            month, "templateSnow",
            std::to_string((float)weatherMonths[mo].snow));
        Rpx::Parsing::replaceOccurences(
            month, "templateNoPhenomenon",
            std::to_string((float)weatherMonths[mo].clear));
      }
      // Rpx::Parsing::replaceOccurences(month, "templateDateRange", "0." +
      // std::to_string(i) + " 30." + std::to_string(i));
      // Rpx::Parsing::replaceOccurences(month, "templateDateRange", "0." +
      // std::to_string(i) + " 30." + std::to_string(i));
      weather.append(month + "\n\t\t");
    }
    Rpx::Parsing::replaceOccurences(content, templateWeather, weather);
    Rpx::Parsing::replaceOccurences(content, "template_provinces", provString);
    pU::writeFile(Fwg::Utils::varsToString(path, "/", (i + 1), ".txt"),
                  content);
  }
}
void weatherPositions(
    const std::string &path,
    const std::vector<std::shared_ptr<Arda::SuperRegion>> &strategicRegions) {
  Logging::logLine("HOI4 Parser: Map: Creating Storms");
  // 1; 2781.24; 9.90; 1571.49; small
  std::string content{""};
  // stateId; pixelX; rotation??; pixelY; rotation??; size
  // 1; arms_factory; 2946.00; 11.63; 1364.00; 0.45; 0

  for (auto i = 0; i < strategicRegions.size(); i++) {
    if (!strategicRegions[i] || strategicRegions[i]->ID != i ||
        strategicRegions[i]->ardaRegions.empty())
      throw std::runtime_error(
          "Invalid strategic region in weather position export");
    // const auto &region =
    //     Fwg::Utils::Random::selectRandom(strategicRegions[i]->ardaRegions);
    // const auto prov = Fwg::Utils::Random::selectRandom(region->provinces);
    // const auto pix =
    // Fwg::Utils::Random::selectRandom(prov->getPixelsForManipulation());
    const auto pix = strategicRegions[i]->position.weightedCenter;
    auto widthPos = pix % Cfg::Values().width;
    auto heightPos = pix / Cfg::Values().width;
    std::vector<std::string> arguments{
        std::to_string(i + 1), std::to_string(widthPos), std::to_string(9.90),
        std::to_string(heightPos), "small"};
    content.append(pU::csvFormat(arguments, ';', false));
  }
  pU::writeFile(path, content);
}

void supply(const std::string &path,
            const std::vector<std::vector<int>> &supplyNodeConnections,
            const std::vector<SupplyHub> &supplyHubs) {
  std::string supplyNodes = "";
  std::string railways = "";
  std::set<int> nodes;
  for (const auto &connection : supplyNodeConnections) {
    if (connection.size() <= 1)
      continue;

    railways += "1 ";
    railways += std::to_string(connection.size());
    railways += " ";
    for (auto prov : connection) {
      railways += std::to_string(prov + 1);
      railways += " ";
    }
    railways += "\n";
  }
  for (const auto &hub : supplyHubs)
    nodes.insert(hub.provinceID);
  for (const auto &node : nodes) {
    supplyNodes.append("1 " + std::to_string(node + 1) + "\n");
  }

  pU::writeFile(path + "supply_nodes.txt", supplyNodes);
  pU::writeFile(path + "railways.txt", railways);
}
} // namespace Map

namespace Common {
void commonDecisions(const std::string &path,
                     const Rpx::Hoi4::DecisionData &decisionData) {
  std::string resourceContent =
      "###rpx generated decisions.\nprospect_for_resources = {\n";

  for (const auto &resDecision : decisionData.resourceDecisions) {
    resourceContent.append(resDecision + "\n");
  }

  resourceContent.append("}\n");
  pU::writeFile(path + "resource_prospecting.txt", resourceContent);
}
} // namespace Common

namespace Countries {

void commonCountries(const std::string &path, const std::string &hoiPath,
                     const CountryMap &countries) {
  Logging::logLine("HOI4 Parser: Common: Writing Countries");
  Fwg::IO::Utils::clearFilesOfType(path, ".txt");
  const auto content = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                    "hoi4/common/country_default.txt");
  const auto colorsTxtTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath + "hoi4/common/colors.txt");
  std::string colorsTxt = pU::readFile(hoiPath);
  for (const auto &country : countries) {
    auto tempPath = path + country->name + ".txt";
    auto countryText{content};

    auto col = Fwg::Utils::varsToString(country->colour);
    auto colourString = Rpx::Parsing::replaceOccurences(col, ";", " ");
    Rpx::Parsing::replaceOccurences(countryText, "templateCulture",
                                    country->gfxCulture);
    Rpx::Parsing::replaceOccurences(countryText, "templateColour",
                                    colourString);
    pU::writeFile(tempPath, countryText);
    auto templateCopy{colorsTxtTemplate};
    Rpx::Parsing::replaceOccurences(templateCopy, "templateTag", country->tag);
    Rpx::Parsing::replaceOccurences(templateCopy, "templateColour",
                                    colourString);
    colorsTxt.append(templateCopy);
  }
  pU::writeFile(path + "colors.txt", colorsTxt);
}

void commonCountryTags(const std::string &path, const CountryMap &countries) {
  Logging::logLine("HOI4 Parser: Common: Writing Country Tags");
  std::string content = "";
  for (const auto &country : countries)
    content.append(country->tag + " = \"countries/" + country->name +
                   ".txt\"\n");
  pU::writeFile(path, content);
}

void commonCharacters(const std::string &path, const CountryMap &countries,
                      bool customAi) {
  Logging::logLine("HOI4 Parser: Common: Writing Characters");
  // Hiring policy is authored by rpxtool. Keep trait classification and
  // weights in those assets, rather than duplicating game rules in the
  // character writer.
  const auto aiPath = std::filesystem::path(Fwg::Cfg::Values().resourcePath) /
                      "hoi4/advisor_ai";
  auto readRequired = [](const std::filesystem::path &asset) {
    if (!std::filesystem::is_regular_file(asset))
      throw std::runtime_error("Missing political advisor AI resource: " +
                               asset.string());
    return pU::readFile(asset.string());
  };
  const auto defaultAI = readRequired(aiPath / "default.txt");
  const auto conflictAI = readRequired(aiPath / "conflict.txt");
  if (defaultAI.find("ai_will_do") == std::string::npos ||
      conflictAI.find("templateConflictConditions") == std::string::npos)
    throw std::runtime_error("Invalid political advisor AI templates in " +
                             aiPath.string());
  std::map<std::string, std::string> traitConditions;
  for (const auto &entry : std::filesystem::directory_iterator(aiPath)) {
    const auto &asset = entry.path();
    if (!entry.is_regular_file() || asset.extension() != ".txt" ||
        asset.stem() == "default" || asset.stem() == "conflict")
      continue;
    traitConditions.emplace(asset.stem().string(), readRequired(asset));
  }
  std::set<std::string> unknownTraits;
  const auto militaryRules = loadMilitaryAdvisorRules(aiPath / "military");
  Fwg::IO::Utils::clearFilesOfType(path, ".txt");
  const auto characterTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/common/characters/characterTemplate.txt");
  const auto advisorTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/common/characters/advisorTemplate.txt");
  const auto leaderTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/common/characters/leaderTemplate.txt");
  const auto civilianTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/common/characters/civilianTemplate.txt");
  std::map<Arda::Type, std::string> slotTypes = {
      {Arda::Type::Politician, "political_advisor"},
      {Arda::Type::ArmyChief, "army_chief"},
      {Arda::Type::NavyChief, "navy_chief"},
      {Arda::Type::AirForceChief, "air_chief"},
      {Arda::Type::Theorist, "theorist"},
      {Arda::Type::HighCommand, "high_command"}};
  // map to randomly get one of the ideologies
  std::map<Arda::Utils::Ideology, std::vector<std::string>> ideologyMap{
      {Arda::Utils::Ideology::FASCISM,
       {"rexism", "falangism", "fascism_ideology", "nazism"}},
      {Arda::Utils::Ideology::COMMUNISM,
       {"marxism", "leninism", "stalinism", "anti_revisionism",
        "anarchist_communism"}},
      {Arda::Utils::Ideology::DEMOCRATIC,
       {"conservatism", "liberalism", "socialism"}},
      {Arda::Utils::Ideology::NEUTRALITY,
       {"despotism", "oligarchism", "moderatism", "centrism"}}};

  for (const auto &country : countries) {
    std::string content = "characters = {\n";

    auto tempPath = path + country->tag + ".txt";
    for (const auto &character : country->characters) {
      auto characterText = characterTemplate;
      const bool commander = character.type == Arda::Type::ArmyGeneral ||
                             character.type == Arda::Type::FieldMarshal;
      if (commander) {
        std::string block = character.type == Arda::Type::FieldMarshal
                                ? "field_marshal"
                                : "corps_commander";
        block += " = { traits = { templateTraits }\n";
        block += "skill = " + std::to_string(character.skill) + "\n";
        block +=
            "attack_skill = " + std::to_string(character.attackSkill) + "\n";
        block +=
            "defense_skill = " + std::to_string(character.defenseSkill) + "\n";
        block += "planning_skill = " + std::to_string(character.planningSkill) +
                 "\n";
        block +=
            "logistics_skill = " + std::to_string(character.logisticsSkill) +
            "\n}\n";
        Rpx::Parsing::replaceOccurences(characterText, "templateCharacterType",
                                        block + "templatePortraitBlock");
      } else if (character.type == Arda::Type::Leader) {
        Rpx::Parsing::replaceOccurences(characterText, "templateCharacterType",
                                        leaderTemplate);
      } else if (character.type != Arda::Type::ArmyGeneral &&
                 character.type != Arda::Type::FleetAdmiral) {
        Rpx::Parsing::replaceOccurences(characterText, "templateCharacterType",
                                        advisorTemplate);
      }
      Rpx::Parsing::replaceOccurences(characterText, "templateCountryTag",
                                      country->tag);
      // replace spaces with underscores in the name and surname
      auto name = character.name;
      auto surname = character.surname;
      Rpx::Parsing::replaceOccurences(name, " ", "_");
      Rpx::Parsing::replaceOccurences(surname, " ", "_");

      Rpx::Parsing::replaceOccurences(characterText, "templateName", name);
      Rpx::Parsing::replaceOccurences(characterText, "templateLastName",
                                      surname);
      Rpx::Parsing::replaceOccurences(characterText, "templateType",
                                      slotTypes[character.type]);
      Rpx::Parsing::replaceOccurences(
          characterText, "templateIdeology",
          commander ? ""
                    : Fwg::Utils::Random::selectRandom(
                          ideologyMap[character.ideology]));

      std::string traits = "";
      for (const auto &trait : character.traits) {
        traits.append(trait + " ");
      }
      Rpx::Parsing::replaceOccurences(characterText, "templateTraits", traits);
      std::string advisorAI;
      if (character.type == Arda::Type::Politician) {
        std::string conditions;
        for (const auto &trait : character.traits) {
          const auto rule = traitConditions.find(trait);
          if (rule == traitConditions.end()) {
            if (unknownTraits.insert(trait).second)
              Logging::logLine(
                  "Warning: No political advisor AI rule for trait " + trait +
                  "; using neutral hiring weight");
          } else {
            conditions += rule->second + "\n";
          }
        }
        advisorAI = defaultAI;
        if (conditions.find_first_not_of(" \t\r\n") != std::string::npos) {
          advisorAI = conflictAI;
          Rpx::Parsing::replaceOccurences(
              advisorAI, "templateConflictConditions", conditions);
        }
      } else if (const auto slot = militaryAdvisorSlot(character.type);
                 !slot.empty()) {
        const MilitaryAdvisorRule *rule = nullptr;
        for (const auto &trait : character.traits) {
          const auto found = std::find_if(
              militaryRules.begin(), militaryRules.end(),
              [&](const auto &candidate) {
                return candidate.trait == trait && candidate.slot == slot;
              });
          if (found != militaryRules.end()) {
            if (rule)
              throw std::runtime_error(
                  "Multiple military specializations on advisor " +
                  character.name);
            rule = &*found;
          } else if (unknownTraits.insert(trait).second) {
            Logging::logLine("Warning: No military advisor AI rule for trait " +
                             trait + "; using neutral hiring weight");
          }
        }
        advisorAI = rule ? militaryAdvisorScript(
                               *rule, country->tag + "_" + name + "_" + surname)
                         : defaultAI;
      }
      if (!customAi)
        advisorAI = "ai_will_do = { factor = 1 }";
      Rpx::Parsing::replaceOccurences(characterText, "templateAdvisorAI",
                                      advisorAI);
      if (character.portraitPath != "") {
        Rpx::Parsing::replaceOccurences(
            characterText, "templatePortraitBlock",
            commander
                ? "portraits = { army = { large = templatePortraitName } }"
                : civilianTemplate);
        Rpx::Parsing::replaceOccurences(characterText, "templatePortraitName",
                                        character.portraitPath);
      } else {
        Rpx::Parsing::replaceOccurences(characterText, "templatePortraitBlock",
                                        "");
      }

      // Rpx::Parsing::replaceOccurences(characterText, "templateIdeology",
      //                                 character.ideology);
      // Rpx::Parsing::replaceOccurences(characterText, "templateTraits",
      //                                 character->traits);
      content.append(characterText);
    }
    content.append("}");
    pU::writeFile(tempPath, content);
  }
}

void commonNames(const std::string &path, const CountryMap &countries) {

  Logging::logLine("HOI4 Parser: Common: Naming people");
  const auto countryNamesTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/common/names/countryNamesTemplate.txt");
  auto content = pU::readFile(Fwg::Cfg::Values().resourcePath +
                              "hoi4/common/names/00_names.txt");

  for (const auto &country : countries) {
    if (country->ownedRegions.empty())
      continue;
    auto nameTemplate = countryNamesTemplate;
    Rpx::Parsing::replaceOccurences(nameTemplate, "templateCountryTag",
                                    country->tag);
    Rpx::Parsing::replaceOccurences(nameTemplate, "templateMaleNames",
                                    country->maleNamePool);
    Rpx::Parsing::replaceOccurences(nameTemplate, "templateFemaleNames",
                                    country->femaleNamePool);
    Rpx::Parsing::replaceOccurences(nameTemplate, "templateSurnames",
                                    country->surnamePool);
    content.append(nameTemplate);
  }
  pU::writeFile(path, content);
}

void foci(const std::string &path, const CountryMap &countries) {
  Logging::logLine("HOI4 Parser: History: Demanding Danzig");
  Fwg::IO::Utils::clearFilesOfType(path, ".txt");

  for (const auto &country : countries) {
    pU::writeFile(path + country->name + ".txt", country->focusTree);
  }
}

void ideas(const std::string &path, const CountryMap &countries) {
  Fwg::IO::Utils::clearFilesOfType(path, ".txt");
  for (const auto &country : countries) {
    pU::writeFile(path + country->name + ".txt", country->ideas);
  }

  // Shared idea definitions are selected by ExportResources.
}

void flags(const std::string &path, const CountryMap &countries) {
  Logging::logLine("HOI4 Parser: Gfx: Printing Flags");
  using namespace Arda::Gfx::Textures;
  Fwg::IO::Utils::clearFilesOfType(path, ".tga");
  for (const auto &country : countries) {
    writeTGA(country->flag.width, country->flag.height, country->flag.getFlag(),
             path + country->tag + ".tga");
    writeTGA(
        country->flag.width / 2, country->flag.height / 2,
        country->flag.resize(country->flag.width / 2, country->flag.height / 2),
        path + "/medium/" + country->tag + ".tga");
    writeTGA(10, 7, country->flag.resize(10, 7),
             path + "/small/" + country->tag + ".tga");
  }
}

void historyCountries(
    const std::string &path, const CountryMap &countries,
    const std::string &gamePath,
    const std::map<ShipClassType, std::string> &shipClassNames) {
  Logging::logLine("HOI4 Parser: History: Writing Country History");
  Fwg::IO::Utils::clearFilesOfType(path, ".txt");
  // now compat countries
  compatibilityHistory(path, gamePath, !countries.empty());

  const auto content = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                    "hoi4/history/country_template.txt");

  const auto navyTemplateFile =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/history/navy/baseVariantFile.txt");
  const auto navyTechFile = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                         "hoi4/history/navy/navyTechs.txt");
  const auto airTemplateFile =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/history/airforce/baseVariantFile.txt");
  const auto armorTemplateFile =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/history/army/baseVariantFile.txt");

  for (const auto &country : countries) {
    auto tempPath = path + country->tag + " - " + country->name + ".txt";
    auto countryText{content};

    const bool startingAgency = !country->ownedRegions.empty() &&
                                (country->rank == Arda::Rank::GreatPower ||
                                 country->rank == Arda::Rank::SecondaryPower ||
                                 country->rank == Arda::Rank::RegionalPower);
    Rpx::Parsing::replaceOccurences(
        countryText, "templateIntelligenceAgency",
        startingAgency
            ? "if = {\n\tlimit = {\n\t\thas_dlc = \"La Resistance\"\n"
              "\t\thas_intelligence_agency = no\n\t}\n"
              "\tcreate_intelligence_agency = yes\n}\n"
            : "");

    Rpx::Parsing::replaceOccurences(
        countryText, "templateCapital",
        std::to_string(country->capitalRegionID + 1));

    // technologies
    std::string techs = "";
    for (auto &techEra : country->infantryTechs) {
      for (auto &tech : techEra.second) {
        techs += tech.name + "= 1\n\t";
      }
    }
    for (auto &techEra : country->industryElectronicTechs) {
      for (auto &tech : techEra.second) {
        techs += tech.name + "= 1\n\t";
      }
    }
    // replace
    Rpx::Parsing::replaceOccurences(countryText, "templateGenericTechBlock",
                                    techs);

    // variants for armor, airforce and navy are predetermined strings, as their
    // assembly is rather difficult due to vanilla/dlc variations

    Rpx::Parsing::replaceOccurences(countryText, "templateNavalBlock",
                                    navyTemplateFile);
    Rpx::Parsing::replaceOccurences(countryText, "templateAirBlock",
                                    airTemplateFile);
    Rpx::Parsing::replaceOccurences(countryText, "templateArmorBlock",
                                    armorTemplateFile);

    Rpx::Parsing::replaceOccurences(countryText, "templateResearchSlots",
                                    std::to_string(country->researchSlots));
    Rpx::Parsing::replaceOccurences(countryText, "templateConvoys",
                                    std::to_string(country->convoyAmount));
    // ensure to only write two decimal places for stability and war support, as
    // the game does not accept more than that
    Rpx::Parsing::replaceOccurences(
        countryText, "templateStability",
        std::format("{:.2f}", static_cast<double>(country->stability) / 100.0));

    Rpx::Parsing::replaceOccurences(
        countryText, "templateWarSupport",
        std::format("{:.2f}",
                    static_cast<double>(country->warSupport) / 100.0));

    // laws
    {
      std::string lawsBlock;
      if (!country->conscriptionLaw.empty())
        lawsBlock += country->conscriptionLaw + "\n";
      if (!country->economyLaw.empty())
        lawsBlock += country->economyLaw + "\n";
      if (!country->tradeLaw.empty())
        lawsBlock += country->tradeLaw + "\n";
      if (!lawsBlock.empty())
        lawsBlock = "add_ideas = {\n" + lawsBlock + "}\n";
      Rpx::Parsing::replaceOccurences(countryText, "templateLaws", lawsBlock);
    }

    Rpx::Parsing::replaceOccurences(countryText, "templateTag", country->tag);
    Rpx::Parsing::replaceOccurences(
        countryText, "templateParty",
        Arda::Utils::ideologyToString.at(country->ideology));

    Rpx::Parsing::replaceOccurences(countryText, "templateAllowElections",
                                    country->allowElections ? "yes" : "no");
    Rpx::Parsing::replaceOccurences(countryText, "templateLastElection",
                                    country->lastElection);
    Rpx::Parsing::replaceOccurences(countryText, "templateFasPop",
                                    std::to_string(country->parties[0]));
    Rpx::Parsing::replaceOccurences(countryText, "templateDemPop",
                                    std::to_string(country->parties[1]));
    Rpx::Parsing::replaceOccurences(countryText, "templateComPop",
                                    std::to_string(country->parties[2]));
    Rpx::Parsing::replaceOccurences(countryText, "templateNeuPop",
                                    std::to_string(country->parties[3]));

    std::string factionCreation;
    std::string factionMembers;
    if (country->faction && country->tag == country->faction->factionLeader) {
      factionCreation = "create_faction_from_template = " +
                        country->faction->faction_template;
      std::set<std::string> written;
      for (const auto &tag : country->faction->memberTags)
        if (written.insert(tag).second)
          factionMembers += "add_to_faction = " + tag + "\n";
    }
    Rpx::Parsing::replaceOccurences(countryText, "templateFactionTemplate",
                                    factionCreation);
    Rpx::Parsing::replaceOccurences(countryText, "templateFactionAdd",
                                    factionMembers);

    // to map from bba techs to vanilla air techs
    std::map<std::string, std::string> airTechMap{
        {"bba_early_transport_plane", "early_transport_plane"},
        {"iw_small_airframe", "early_fighter"},
        {"iw_medium_airframe", "early_bomber"},
        {"iw_large_airframe", "strategic_bomber1"},
        {"air_torpedoe_1", "naval_bomber1"},
        {"photo_reconnaisance", "scout_plane1"},
        {"early_bombs", "CAS1"}};
    std::string vanillaAirTechs = "";
    std::string bbaAirTechs = "";
    for (auto &techEra : country->airTechs) {
      for (auto &tech : techEra.second) {
        bbaAirTechs += tech.name + " = 1\n\t\t\t";
        if (airTechMap.find(tech.name) != airTechMap.end()) {
          vanillaAirTechs += airTechMap[tech.name] + " = 1\n\t\t\t";
        }
      }
    }
    Rpx::Parsing::replaceOccurences(countryText, "templateVanillaAirTechs",
                                    vanillaAirTechs);
    Rpx::Parsing::replaceOccurences(countryText, "templateBbaAirTechs",
                                    bbaAirTechs);

    // air variants
    const auto airVariantsTemplate =
        pU::readFile(Fwg::Cfg::Values().resourcePath +
                     "hoi4/history/airforce/baseVariant.txt");
    std::string airVariants = "";
    for (const auto &airVariant : country->planeVariants) {
      std::string variantString = airVariantsTemplate;
      std::string moduleString;
      for (auto &airModule : airVariant.bbaModules) {
        moduleString.append("\t\t\t" + airModule.first + " = " +
                            airModule.second + "\n");
      }
      Rpx::Parsing::replaceOccurences(variantString, "templateModules",
                                      moduleString);
      Rpx::Parsing::replaceOccurences(variantString, "templateVariantName",
                                      airVariant.name);
      Rpx::Parsing::replaceOccurences(variantString, "templateFrameType",
                                      airVariant.bbaFrameName);
      airVariants.append(variantString);
    }
    Rpx::Parsing::replaceOccurences(countryText, "templateAirVariants",
                                    airVariants);

    // same for armor
    std::map<std::string, std::string> armorTechMap{
        {"gwtank_chassis", "gwtank"},
        {"basic_light_tank_chassis", "basic_light_tank"},
        {"basic_heavy_tank_chassis", "basic_heavy_tank"},
        {"improved_light_tank_chassis", "improved_light_tank"}};
    std::string vanillaArmorTechs = "";
    std::string nsbArmorTechs = "";
    for (auto &techEra : country->armorTechs) {
      for (auto &tech : techEra.second) {
        nsbArmorTechs += tech.name + " = 1\n\t\t";
        if (armorTechMap.find(tech.name) != armorTechMap.end()) {
          vanillaArmorTechs += armorTechMap[tech.name] + " = 1\n\t\t";
        }
      }
    }
    Rpx::Parsing::replaceOccurences(countryText, "templateVanillaArmorTechs",
                                    vanillaArmorTechs);
    Rpx::Parsing::replaceOccurences(countryText, "templateNsbArmorTechs",
                                    nsbArmorTechs);

    const auto armorVariantTemplate = pU::readFile(
        Fwg::Cfg::Values().resourcePath + "hoi4/history/army/baseVariant.txt");
    std::string armorVariants = "";
    for (const auto &tankVariant : country->tankVariants) {
      std::string variantString = armorVariantTemplate;
      std::string moduleString;
      for (auto &tankModule : tankVariant.nsbModules) {
        moduleString.append("\t\t\t" + tankModule.first + " = " +
                            tankModule.second + "\n");
      }
      Rpx::Parsing::replaceOccurences(variantString, "templateModules",
                                      moduleString);
      Rpx::Parsing::replaceOccurences(variantString, "templateVariantName",
                                      tankVariant.name);
      Rpx::Parsing::replaceOccurences(variantString, "templateChassisType",
                                      tankVariant.bbaArmorName);
      armorVariants.append(variantString);
    }
    Rpx::Parsing::replaceOccurences(countryText, "templateTankVariants",
                                    armorVariants);

    std::string navyTechs = "";
    std::string mtgNavyTechs = "";
    std::set<std::string> ownedVanillaTechs;
    std::set<std::string> ownedMtgTechs;
    for (auto &navyTechEra : country->navyTechs) {
      for (auto &navyTech : navyTechEra.second)
        ownedMtgTechs.insert(navyTech.name);
    }
    std::vector<std::string> vanillaVariants;
    std::vector<std::string> mtgVariants;
    // now replace all class names
    for (auto &eraShipClasses : country->shipClasses) {
      for (auto &shipClass : eraShipClasses.second) {

        // search key build: first for vanilla: vanilla,0 for Interwar, 1 for
        // Buildup, shipClassNames value
        std::string searchKey = ",";
        if (shipClass.era == TechEra::Interwar) {
          searchKey += "0,";
        } else if (shipClass.era == TechEra::Buildup) {
          searchKey += "1,";
        }
        searchKey += shipClassNames.at(eraShipClasses.first);
        std::string vanillaHullType =
            pU::getValue(navyTechFile, "vanilla" + searchKey);
        ownedVanillaTechs.insert(vanillaHullType);
        std::string mtgHullType = pU::getValue(navyTechFile, "mtg" + searchKey);
        ownedMtgTechs.insert(mtgHullType);
        std::string vanillaVariant =
            "\t\tcreate_equipment_variant = {\n\t\t\tname = \"" +
            shipClass.name + "\"\n";
        std::string mtgVariant = vanillaVariant;
        vanillaVariant += "\t\t\ttype = " + shipClass.vanillaShipType + "\n";
        vanillaVariant += "\t\t\tupgrades = {\n";
        if (shipClass.type != ShipClassType::Destroyer) {
          vanillaVariant += "\t\t\t\tship_reliability_upgrade = 1\n";
        }
        if (shipClass.type != ShipClassType::Destroyer &&
            shipClass.type != ShipClassType::Submarine &&
            shipClass.type != ShipClassType::LightCruiser &&
            shipClass.type != ShipClassType::Carrier) {
          vanillaVariant += "\t\t\t\tship_armor_upgrade = 1\n";
        }
        if (shipClass.type == ShipClassType::LightCruiser ||
            shipClass.type == ShipClassType::Destroyer) {
          vanillaVariant += "\t\t\t\tship_anti_air_upgrade = 1\n";
        }
        if (shipClass.type == ShipClassType::Destroyer) {
          vanillaVariant += "\t\t\t\tship_torpedo_upgrade = 1\n";
        }
        if (shipClass.type == ShipClassType::Submarine) {
          vanillaVariant += "\t\t\t\tsub_torpedo_upgrade = 1\n";
        }
        if (shipClass.type != ShipClassType::Submarine &&
            shipClass.type != ShipClassType::Destroyer &&
            shipClass.type != ShipClassType::Carrier) {
          vanillaVariant += "\t\t\t\tship_gun_upgrade = 1\n";
        }
        if (shipClass.type == ShipClassType::Destroyer) {
          vanillaVariant += "\t\t\t\tdestroyer_engine_upgrade = 1\n";
        } else if (shipClass.type == ShipClassType::Submarine) {
          vanillaVariant += "\t\t\t\tsub_engine_upgrade = 1\n";
        } else {
          vanillaVariant += "\t\t\t\tship_engine_upgrade = 1\n";
        }
        // stealth for submarines only
        if (shipClass.type == ShipClassType::Submarine) {
          vanillaVariant += "\t\t\t\tsub_stealth_upgrade = 1\n";
        }
        // ASW for destroyers only
        if (shipClass.type == ShipClassType::Destroyer) {
          vanillaVariant += "\t\t\t\tship_ASW_upgrade = 1\n";
        }
        // deck space for carriers only
        if (shipClass.type == ShipClassType::Carrier) {
          vanillaVariant += "\t\t\t\tship_deckspace_upgrade = 1\n";
        }
        vanillaVariant += "\t\t\t}\n\t\t}\n";

        mtgVariant += "\t\t\ttype = " + shipClass.mtgHullname + "\n";
        mtgVariant += "\t\t\tparent_version = 0\n";

        mtgVariant += "\t\t\tmodules = {\n";
        for (auto &mtgModule : shipClass.mtgModules) {
          mtgVariant +=
              "\t\t\t\t" + mtgModule.first + " = " + mtgModule.second + "\n";
        }
        mtgVariant += "\t\t\t}\n\t\t}\n";
        vanillaVariants.push_back(vanillaVariant);
        mtgVariants.push_back(mtgVariant);
      }
    }
    for (auto &tech : ownedVanillaTechs) {
      navyTechs += tech + " = 1\n\t";
    }
    for (auto &tech : ownedMtgTechs) {
      mtgNavyTechs += tech + " = 1\n\t";
    }
    std::string vanillaVariantsString = "";
    std::string mtgVariantsString = "";
    for (auto &variant : vanillaVariants) {
      vanillaVariantsString += variant;
    }
    for (auto &variant : mtgVariants) {
      mtgVariantsString += variant;
    }

    Rpx::Parsing::replaceOccurences(countryText, "templateNavyTech", navyTechs);
    Rpx::Parsing::replaceOccurences(countryText, "templateMtgNavyTech",
                                    mtgNavyTechs);
    Rpx::Parsing::replaceOccurences(countryText, "templateVariants",
                                    vanillaVariantsString);
    Rpx::Parsing::replaceOccurences(countryText, "templateMtgVariants",
                                    mtgVariantsString);

    // now gather characters, with a line of "recruit_character = id"
    std::string characters = "";
    for (auto &character : country->characters) {
      auto name = character.name;
      auto surname = character.surname;
      Rpx::Parsing::replaceOccurences(name, " ", "_");
      Rpx::Parsing::replaceOccurences(surname, " ", "_");
      characters += "recruit_character = " + country->tag + "_" + name + "_" +
                    surname + "\n";
    }
    Rpx::Parsing::replaceOccurences(countryText, "templateCharacters",
                                    characters);

    pU::writeFile(tempPath, countryText);
  }
}
void historyUnits(const std::string &path, const CountryMap &countries) {
  Logging::logLine("HOI4 Parser: History: Deploying the Troops");
  Fwg::IO::Utils::clearFilesOfType(path, ".txt");
  const auto defaultTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/history/army/defaultUnitTemplate.txt");
  const auto unitBlock = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                      "hoi4/history/army/unitBlock.txt");

  const auto divisionTemplateFile =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/history/army/divisionTemplate.txt");
  const auto baseAirFile =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/history/airforce//baseAirFile.txt");
  const auto baseWingFile =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/history/airforce//baseWingFile.txt");
  const auto baseAirbaseFile =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/history/airforce//baseAirbaseFile.txt");
  // map from regiment type to string
  std::map<CombatRegimentType, std::string> regimentTypeMap{
      {CombatRegimentType::Infantry, "infantry"},
      {CombatRegimentType::Irregulars, "infantry"},
      {CombatRegimentType::Cavalry, "cavalry"},
      {CombatRegimentType::Motorized, "motorized"},
      {CombatRegimentType::AntiTank, "anti_tank_brigade"},
      {CombatRegimentType::AntiAir, "anti_air_brigade"},
      {CombatRegimentType::Artillery, "artillery_brigade"},
      {CombatRegimentType::Marines, "marine"},
      {CombatRegimentType::Mountaineers, "mountaineers"},
      {CombatRegimentType::Paratroopers, "paratrooper"},
      {CombatRegimentType::MotorizedAntiAir, "mot_anti_air_brigade"},
      {CombatRegimentType::MotorizedAntiTank, "mot_anti_tank_brigade"},
      {CombatRegimentType::MotorizedArtillery, "mot_artillery_brigade"},
      {CombatRegimentType::LightArmor, "light_armor"}};
  std::map<SupportRegimentType, std::string> supportRegimentTypeMap = {
      {SupportRegimentType::Engineer, "engineer"},
      {SupportRegimentType::Recon, "recon"},
      {SupportRegimentType::FieldHospital, "field_hospital"},
      {SupportRegimentType::Logistics, "logistics"},
      {SupportRegimentType::Maintenance, "maintenance_company"},
      {SupportRegimentType::AntiAir, "anti_air"},
      {SupportRegimentType::Artillery, "artillery"},
      {SupportRegimentType::AntiTank, "anti_tank"}};

  for (const auto &country : countries) {
    std::vector<int> allowedProvinces;
    for (auto &region : country->hoi4Regions) {
      for (auto &prov : region->ardaProvinces) {
        if (!prov->isLake())
          allowedProvinces.push_back(prov->ID);
      }
    }

    // get the template file
    std::string unitFile = defaultTemplate;
    std::string divisionTemplates = "";
    // now insert all the unit templates for this country
    for (const auto divisionTemplate : country->divisionTemplates) {
      auto tempDivisionTemplate = divisionTemplateFile;
      Rpx::Parsing::replaceOccurences(tempDivisionTemplate,
                                      "templateDivisionTemplateName",
                                      divisionTemplate.name);
      // start adding the regiments
      std::string regiments = "";
      for (int i = 0; i < divisionTemplate.regiments.size(); i++) {
        const auto &regimentColumn = divisionTemplate.regiments[i];
        for (int x = 0; x < regimentColumn.size(); x++) {
          regiments += "\t\t\t" + regimentTypeMap.at(regimentColumn[x]) +
                       " = {  x = " + std::to_string(i) +
                       " y = " + std::to_string(x) + " }\n";
        }
      }
      Rpx::Parsing::replaceOccurences(tempDivisionTemplate, "templateRegiments",
                                      regiments);
      std::string supports = "";
      for (int i = 0; i < divisionTemplate.supportRegiments.size(); i++) {
        supports +=
            "\t\t\t" +
            supportRegimentTypeMap.at(divisionTemplate.supportRegiments[i]) +
            " = {  x = 0" + " y = " + std::to_string(i) + " }\n";
      }
      Rpx::Parsing::replaceOccurences(tempDivisionTemplate,
                                      "templateSupportRegiments", supports);
      divisionTemplates += tempDivisionTemplate;
    }

    Rpx::Parsing::replaceOccurences(unitFile, "templateTemplateBlock",
                                    divisionTemplates);

    // now that we have the templates written down, we deploy units of
    // these templates under the "divisions" key in the unitFile
    std::string totalUnits = "";
    for (auto &division : country->divisions) {
      auto tempDivision = unitBlock;
      Rpx::Parsing::replaceOccurences(tempDivision, "templateDivisionName",
                                      division.name);
      Rpx::Parsing::replaceOccurences(
          tempDivision, "templateLocation",
          std::to_string(division.location->ID + 1));
      Rpx::Parsing::replaceOccurences(tempDivision,
                                      "templateDivisionTemplateName",
                                      division.divisionTemplate.name);
      Rpx::Parsing::replaceOccurences(
          tempDivision, "templateStartExperience",
          std::to_string(division.startingExperienceFactor));
      Rpx::Parsing::replaceOccurences(
          tempDivision, "templateStartEquipment",
          std::to_string(division.startingEquipmentFactor));

      totalUnits += tempDivision;
    }

    Rpx::Parsing::replaceOccurences(unitFile, "templateUnitBlock", totalUnits);
    // units
    auto tempPath = path + country->tag + "_1936.txt";
    pU::writeFile(path + country->tag + "_1936.txt", unitFile);
    pU::writeFile(path + country->tag + "_1936_nsb.txt", unitFile);

    // ############# AIRFORCES #############
    std::string airforce = baseAirFile;
    std::string airbases = "";
    // for every airbase, for every wing, write the wing file
    for (auto &airbase : country->airBases) {
      if (airbase->wings.empty())
        continue;
      std::string airbaseFile = baseAirbaseFile;
      std::string wings = "";
      Rpx::Parsing::replaceOccurences(airbaseFile, "templateStateID",
                                      std::to_string(airbase->regionID + 1));
      for (auto &wing : airbase->wings) {
        std::string wingFile = baseWingFile;
        Rpx::Parsing::replaceOccurences(wingFile, "templateName",
                                        wing.variant.name);
        Rpx::Parsing::replaceOccurences(wingFile, "templateCountryTag",
                                        country->tag);
        Rpx::Parsing::replaceOccurences(wingFile, "templateAirFrame",
                                        wing.variant.bbaFrameName);
        Rpx::Parsing::replaceOccurences(wingFile, "templateAmount",
                                        std::to_string(wing.amount));
        wings += wingFile;
      }
      Rpx::Parsing::replaceOccurences(airbaseFile, "templateAirWings", wings);
      airbases += airbaseFile;
    }

    Rpx::Parsing::replaceOccurences(airforce, "templateAirBases", airbases);
    tempPath = path + country->tag + "_1936_air_bba.txt";
    pU::writeFile(tempPath, airforce);
    // now replace the bba frames with vanilla frames
    tempPath = path + country->tag + "_1936_air_legacy.txt";
    for (auto &variant : country->planeVariants) {
      Rpx::Parsing::replaceOccurences(airforce, variant.bbaFrameName,
                                      variant.vanillaFrameName);
    }
    pU::writeFile(tempPath, airforce);

    // ############# NAVIES #############
    const auto baseNavyFile = pU::readFile(
        Fwg::Cfg::Values().resourcePath + "hoi4/history/navy/baseNavyFile.txt");
    const auto baseFleetFile =
        pU::readFile(Fwg::Cfg::Values().resourcePath +
                     "hoi4/history/navy/baseFleetFile.txt");
    const std::string baseShipString =
        "\t\t\tship = { name = \"templateShipName\" definition = "
        "templateShipType "
        "equipment = { templateShipEquipment = { amount = 1 owner = "
        "templateCountryTag version_name = "
        "\"templateClassName\" } }	}\n";
    const std::string mtgShipString =
        "\t\t\tship = { name = \"templateShipName\" definition = "
        "templateShipType "
        "equipment = { templateShipEquipment = { amount = 1 owner = "
        "templateCountryTag version_name = "
        "\"templateClassName\" } }	}\n";

    auto navyFile = baseNavyFile;
    auto mtgNavyFile = baseNavyFile;
    std::string fleets = "";
    std::string mtgFleets = "";
    for (auto &fleet : country->fleets) {
      std::string fleetString = baseFleetFile;
      std::string ships = "";
      std::string mtgShips = "";
      for (int i = 0; i < 2; i++) {
        for (auto &ship : fleet.ships) {
          auto shipString = i ? mtgShipString : baseShipString;
          Rpx::Parsing::replaceOccurences(shipString, "templateShipName",
                                          ship->name);
          Rpx::Parsing::replaceOccurences(
              shipString, "templateShipType",
              ShipClassTypeDefinitions.at(ship->shipClass.type));
          Rpx::Parsing::replaceOccurences(shipString, "templateCountryTag",
                                          country->tag);
          Rpx::Parsing::replaceOccurences(shipString, "templateClassName",
                                          ship->shipClass.name);

          // legacy
          if (i == 0) {
            Rpx::Parsing::replaceOccurences(shipString, "templateShipEquipment",
                                            ship->shipClass.vanillaShipType);
            ships.append(shipString);
          }
          // mtg
          else {
            Rpx::Parsing::replaceOccurences(shipString, "templateShipEquipment",
                                            ship->shipClass.mtgHullname);
            mtgShips.append(shipString);
          }
        }
      }
      Rpx::Parsing::replaceOccurences(fleetString, "templateFleetName",
                                      fleet.name);
      Rpx::Parsing::replaceOccurences(fleetString, "templateTaskForceName",
                                      fleet.name);
      Rpx::Parsing::replaceOccurences(
          fleetString, "templateLocation",
          std::to_string(fleet.startingPort->ID + 1));
      auto mtgFleetString = fleetString;
      Rpx::Parsing::replaceOccurences(fleetString, "templateShips", ships);
      Rpx::Parsing::replaceOccurences(mtgFleetString, "templateShips",
                                      mtgShips);
      fleets.append(fleetString);
      mtgFleets.append(mtgFleetString);
    }
    Rpx::Parsing::replaceOccurences(navyFile, "templateFleets", fleets);
    Rpx::Parsing::replaceOccurences(mtgNavyFile, "templateFleets", mtgFleets);
    tempPath = path + country->tag + "_1936_naval.txt";
    pU::writeFile(tempPath, navyFile);
    tempPath = path + country->tag + "_1936_naval_mtg.txt";
    pU::writeFile(tempPath, mtgNavyFile);
  }
}
void states(const std::string &path,
            const std::vector<std::shared_ptr<Region>> &regions,
            bool includeGeneratedCountries) {
  Logging::logLine("HOI4 Parser: History: Drawing State Borders");
  Fwg::IO::Utils::clearFilesOfType(path, ".txt");
  auto templateContent =
      pU::readFile(Fwg::Cfg::Values().resourcePath + "hoi4/history/state.txt");
  std::vector<std::string> stateCategories{
      "wasteland",  "small_island", "pastoral",   "rural",      "town",
      "large_town", "city",         "large_city", "metropolis", "megalopolis"};
  for (const auto &region : regions) {
    // skip both sea and land regions
    if (!region->isLand()) {
      continue;
    }
    std::string victoryPoints{""};
    std::string provString{""};
    for (const auto &prov : region->provinces) {
      provString.append(std::to_string(prov->ID + 1));
      provString.append(" ");
    }
    for (auto &vp : region->victoryPointsMap) {
      victoryPoints.append("victory_points = { " +
                           std::to_string(vp.first + 1) + " " +
                           std::to_string(vp.second->amount) + "}\n\t\t");
    }
    auto content{templateContent};
    Rpx::Parsing::replaceOccurences(content, "templateID",
                                    std::to_string(region->ID + 1));
    Rpx::Parsing::replaceOccurences(content, "template_provinces", provString);
    Rpx::Parsing::replaceOccurences(content, "templateVictoryPoints",
                                    victoryPoints);
    if (includeGeneratedCountries && region->owner)
      Rpx::Parsing::replaceOccurences(content, "templateOwner",
                                      region->owner->tag);
    else {
      Rpx::Parsing::replaceOccurences(content, "owner = templateOwner", "");
      Rpx::Parsing::replaceOccurences(content, "templateCores", "");
    }
    std::string coresString{""};
    if (includeGeneratedCountries)
      for (auto &core : region->cores) {
        coresString.append("add_core_of = " + core->tag);
        coresString.append("\n\t\t");
      }
    Rpx::Parsing::replaceOccurences(content, "templateCores", coresString);
    Rpx::Parsing::replaceOccurences(
        content, "templateInfrastructure",
        std::to_string(std::clamp(region->infrastructure, 0, 5)));
    Rpx::Parsing::replaceOccurences(
        content, "templateCivilianFactory",
        std::to_string((int)region->civilianFactories));
    Rpx::Parsing::replaceOccurences(content, "templateArmsFactory",
                                    std::to_string((int)region->armsFactories));

    Rpx::Parsing::replaceOccurences(
        content, "templatePopulation",
        std::to_string((int)region->totalPopulation));
    Rpx::Parsing::replaceOccurences(
        content, "templateStateCategory",
        stateCategories[(int)region->stateCategory]);
    if (region->stateCategory == 0) {
      Rpx::Parsing::replaceOccurences(content, "#impassable", "impassable");
    }
    std::string navalBaseContent = "";
    for (auto &[provID, navalBase] : region->navalBases) {
      navalBaseContent +=
          std::to_string(provID + 1) +
          " = {\n\t\t\t\tnaval_base = " + std::to_string(navalBase) +
          "\n\t\t\t}\n\t\t\t";
    }
    Rpx::Parsing::replaceOccurences(content, "templateNavalBases",
                                    navalBaseContent);
    if (region->dockyards > 0)
      Rpx::Parsing::replaceOccurences(content, "templateDockyards",
                                      std::to_string((int)region->dockyards));
    else
      Rpx::Parsing::replaceOccurences(content, "dockyard = templateDockyards",
                                      "");
    if (region->airBase)
      Rpx::Parsing::replaceOccurences(content, "templateAirBase",
                                      std::to_string(region->airBase->level));
    else
      Rpx::Parsing::replaceOccurences(content, "air_base = templateAirBase",
                                      "");

    // resources
    for (const auto &resource :
         std::vector<std::string>{"aluminium", "chromium", "oil", "rubber",
                                  "steel", "tungsten", "coal"}) {
      Rpx::Parsing::replaceOccurences(
          content, "template" + resource,
          std::to_string((int)region->resources.at(resource).amount));
    }
    pU::writeFile(path + "/" + std::to_string(region->ID + 1) + ".txt",
                  content);
  }
}

void portraits(const std::string &path, const CountryMap &countries) {
  // get all the resources from the portraits resources folder
  auto portraitsTemplate = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                        "hoi4/portraits/00_portraits.txt");

  // scientists
  std::string scientistsTemplate = "";

  const auto africanTemplate = pU::readFile(
      Fwg::Cfg::Values().resourcePath + "hoi4/portraits/templateAfrican.txt");
  const auto asianTemplate = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                          "hoi4/portraits/templateAsian.txt");
  const auto caucasianTemplate = pU::readFile(
      Fwg::Cfg::Values().resourcePath + "hoi4/portraits/templateCaucasian.txt");
  const auto arabicTemplate = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                           "hoi4/portraits/templateArabic.txt");
  const auto southAmericanTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/portraits/templateSouthAmerican.txt");

  const auto africanScientistTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/portraits/templateAfricanScientist.txt");
  const auto asianScientistTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/portraits/templateAsianScientist.txt");
  const auto caucasianScientistTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/portraits/templateCaucasianScientist.txt");
  const auto arabicScientistTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/portraits/templateArabicScientist.txt");
  const auto southAmericanScientistTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/portraits/templateSouthAmericanScientist.txt");

  for (auto &country : countries) {
    if (!country->ownedRegions.size())
      continue;
    auto culture = country->getPrimaryCulture();
    Arda::VisualType visualType = Arda::VisualType::ASIAN;
    if (culture)
      visualType = culture->visualType;
    std::string portraitTemplate;
    std::string scientistTemplate;
    if (visualType == Arda::VisualType::AFRICAN) {
      portraitTemplate = africanTemplate;
      scientistTemplate = africanScientistTemplate;
    } else if (visualType == Arda::VisualType::ASIAN) {
      portraitTemplate = asianTemplate;
      scientistTemplate = asianScientistTemplate;
    } else if (visualType == Arda::VisualType::CAUCASIAN) {
      portraitTemplate = caucasianTemplate;
      scientistTemplate = caucasianScientistTemplate;
    } else if (visualType == Arda::VisualType::ARABIC) {
      portraitTemplate = arabicTemplate;
      scientistTemplate = arabicScientistTemplate;
    } else if (visualType == Arda::VisualType::SOUTH_AMERICAN) {
      portraitTemplate = southAmericanTemplate;
      scientistTemplate = southAmericanScientistTemplate;
    }
    // replace the tag
    Rpx::Parsing::replaceOccurences(portraitTemplate, "templateTag",
                                    country->tag);
    Rpx::Parsing::replaceOccurences(scientistTemplate, "templateTag",
                                    country->tag);
    // attach to templates
    portraitsTemplate.append(portraitTemplate);
    scientistsTemplate.append(scientistTemplate);
  }
  pU::writeFile(path + "00_portraits.txt", portraitsTemplate);
  pU::writeFile(path + "998_scientist_portraits.txt", scientistsTemplate);
}

} // namespace Countries
void aiStrategy(
    const std::string &path,
    const std::vector<std::shared_ptr<Arda::ArdaContinent>> &continents) {
  // copy folders ai_areas and ai_strategy from cfg::Values().resourcePath +
  // "/hoi4/common/ to path/common/
  Logging::logLine("HOI4 Parser: Map: Writing AI Strategies");

  std::filesystem::path sourceAiAreas =
      Fwg::Cfg::Values().resourcePath + "hoi4/common/ai_areas";
  std::filesystem::path sourceAiStrategy =
      Fwg::Cfg::Values().resourcePath + "hoi4/common/ai_strategy";

  try {
    // Copy ai_areas folder
    std::filesystem::copy(
        sourceAiAreas, path + "/ai_areas",
        std::filesystem::copy_options::recursive |
            std::filesystem::copy_options::overwrite_existing);

    // Copy ai_strategy folder
    std::filesystem::copy(
        sourceAiStrategy, path + "/ai_strategy",
        std::filesystem::copy_options::recursive |
            std::filesystem::copy_options::overwrite_existing);
  } catch (const std::filesystem::filesystem_error &e) {
    Logging::logLine("HOI4 Parser: Error copying AI Strategies: " +
                     std::string(e.what()));
  }
  // now modify certain files
  auto aiAreasFile = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                  "hoi4/common/ai_areas/default.txt");
  auto aiAreasTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/common/ai_areas_utils/areaTemplate.txt");
  std::string aiAreasContent = "";

  auto aiStrategyFile = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                     "hoi4/common/ai_strategy/default.txt");
  auto aiStrategyTemplate =
      pU::readFile(Fwg::Cfg::Values().resourcePath +
                   "hoi4/common/ai_areas_utils/strategyAreaTemplate.txt");
  std::string aiStrategyContent = "";

  for (const auto &continent : continents) {
    auto name = continent->name;
    // create lowercase continent
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    auto continentString = aiAreasTemplate;
    Rpx::Parsing::replaceOccurences(continentString, "templateArea", name);
    aiAreasContent.append(continentString);
    auto strategyContinentString = aiStrategyTemplate;
    Rpx::Parsing::replaceOccurences(strategyContinentString, "templateArea",
                                    name);
    aiStrategyContent.append(strategyContinentString);
  }
  Rpx::Parsing::replaceOccurences(aiAreasFile, "templateContinents",
                                  aiAreasContent);
  Rpx::Parsing::replaceOccurences(aiStrategyFile, "templateContinents",
                                  aiStrategyContent);
  pU::writeFile(path + "/ai_areas/default.txt", aiAreasFile);
  pU::writeFile(path + "/ai_strategy/default.txt", aiStrategyFile);

  std::filesystem::copy(Fwg::Cfg::Values().resourcePath +
                            "hoi4/common/ai_strategy/rpx_default.txt",
                        path + "/ai_strategy/rpx_default.txt",
                        std::filesystem::copy_options::overwrite_existing);
  std::filesystem::copy(Fwg::Cfg::Values().resourcePath +
                            "hoi4/common/ai_templates/",
                        path + "/ai_templates/",
                        std::filesystem::copy_options::recursive |
                            std::filesystem::copy_options::overwrite_existing);
  const auto equipmentPath =
      Fwg::Cfg::Values().resourcePath + "hoi4/common/ai_equipment/";
  if (std::filesystem::exists(equipmentPath)) {
    std::filesystem::copy(
        equipmentPath, path + "/ai_equipment/",
        std::filesystem::copy_options::recursive |
            std::filesystem::copy_options::overwrite_existing);
  }
  const auto tokenPath = Fwg::Cfg::Values().resourcePath +
                         "hoi4/common/synchronized_dynamic_tokens/";
  if (std::filesystem::exists(tokenPath)) {
    std::filesystem::copy(
        tokenPath, path + "/synchronized_dynamic_tokens/",
        std::filesystem::copy_options::recursive |
            std::filesystem::copy_options::overwrite_existing);
  }
  // Role icons accompany AI templates in both interface and texture folders.
  const auto resourceRoot =
      std::filesystem::path(Fwg::Cfg::Values().resourcePath + "hoi4");
  const auto modRoot = (std::filesystem::path(path) / "..").lexically_normal();
  for (const auto *family : {"common/ai_navy", "common/defines",
                             "common/military_industrial_organization",
                             "common/scripted_localisation"}) {
    const auto source = resourceRoot / family;
    if (std::filesystem::is_directory(source)) {
      std::filesystem::create_directories(modRoot / family);
      std::filesystem::copy(
          source, modRoot / family,
          std::filesystem::copy_options::recursive |
              std::filesystem::copy_options::overwrite_existing);
    }
  }
  for (const auto &relative :
       {"interface/rpx_army_icons.gfx", "gfx/interface/rpx_army_icons"}) {
    const auto source = resourceRoot / relative;
    if (std::filesystem::exists(source)) {
      const auto destination = modRoot / relative;
      std::filesystem::create_directories(destination.parent_path());
      std::filesystem::copy(
          source, destination,
          std::filesystem::copy_options::recursive |
              std::filesystem::copy_options::overwrite_existing);
    }
  }
}

void events(const std::string &path) {

  Logging::logLine("HOI4 Parser: Map: Writing events");
  std::filesystem::path sourceEvents =
      Fwg::Cfg::Values().resourcePath + "hoi4/events";
  std::filesystem::path sourceOpinionModifiers =
      Fwg::Cfg::Values().resourcePath + "hoi4/common/opinion_modifiers";
  try {

    // Copy events folder
    std::filesystem::copy(
        sourceEvents, path + "/events",
        std::filesystem::copy_options::recursive |
            std::filesystem::copy_options::overwrite_existing);
  } catch (const std::filesystem::filesystem_error &e) {
    Logging::logLine("HOI4 Parser: Error copying Events: " +
                     std::string(e.what()));
  }
  try {

    // Copy common/opinion_modifiers folder
    std::filesystem::copy(sourceOpinionModifiers,
                          path + "/common/opinion_modifiers",
                          std::filesystem::copy_options::recursive);
  } catch (const std::filesystem::filesystem_error &e) {
    Logging::logLine("HOI4 Parser: Error copying common/opinion_modifiers: " +
                     std::string(e.what()));
  }
}

void commonBookmarks(const std::string &path,
                     const CountryMap &selectedCountries) {
  auto content = pU::readFile(Fwg::Cfg::Values().resourcePath +
                              "hoi4/common/bookmarks/the_gathering_storm.txt");
  const auto major = Rpx::Parsing::getBracketBlock(content, "templateMajorTAG");
  const auto minor = Rpx::Parsing::getBracketBlock(content, "templateMinorTAG");
  Rpx::Parsing::removeBracketBlockFromKey(content, "templateMajorTAG");
  Rpx::Parsing::removeBracketBlockFromBracket(content, "templateMinorTAG");
  std::string entries;
  for (size_t i = 0; i < selectedCountries.size(); ++i) {
    auto entry = i < 7 ? major : minor;
    Rpx::Parsing::replaceOccurences(
        entry, "templateIdeology",
        Arda::Utils::ideologyToString.at(selectedCountries[i]->ideology));
    Rpx::Parsing::replaceOccurences(
        entry, i < 7 ? "templateMajorTAG" : "templateMinorTAG",
        selectedCountries[i]->tag);
    entries += entry + "\n\t\t";
  }
  Rpx::Parsing::replaceOccurences(content, "templateMinorTAG=", entries);
  pU::writeFile(path + "the_gathering_storm.txt", content);
}
void dynamicModifiers(std::string resources, std::string modPath) {
  Fwg::Utils::Logging::logLine("HOI4 Parser: Dynamic Modifiers: Copying Files");
  // copy all files from resources to modPath
  std::filesystem::copy(resources, modPath,
                        std::filesystem::copy_options::overwrite_existing);
}

void onActions(const std::string &path) {
  Logging::logLine("HOI4 Parser: Map: Writing on_actions");
  std::filesystem::path sourceOnActions =
      Fwg::Cfg::Values().resourcePath + "hoi4/common/on_actions";
  try {
    // Copy on_actions folder
    std::filesystem::copy(
        sourceOnActions, path + "/common/on_actions",
        std::filesystem::copy_options::recursive |
            std::filesystem::copy_options::overwrite_existing);
  } catch (const std::filesystem::filesystem_error &e) {
    Logging::logLine("HOI4 Parser: Error copying on_actions: " +
                     std::string(e.what()));
  }
}

void scriptedEffects(std::string resources, std::string modPath) {
  Fwg::Utils::Logging::logLine("HOI4 Parser: Scripted Effects: Copying Files");
  // copy all files from resources to modPath
  std::filesystem::copy(resources, modPath,
                        std::filesystem::copy_options::overwrite_existing);
}
void scriptedTriggers(std::string resources, std::string modPath) {
  Fwg::Utils::Logging::logLine("HOI4 Parser: Scripted Triggers: Copying Files");
  // copy all files from resources to modPath
  std::filesystem::copy(resources, modPath,
                        std::filesystem::copy_options::overwrite_existing);
}
// filter out simple to filter blocks from the common folder, removing
// potential error sources from vanilla countries
void commonFiltering(const std::string &gamePath, const std::string &modPath) {
  Logging::logLine("HOI4 Parser: Common: Filtering Files");
  std::vector<std::string> filenames{
      "/common/scripted_triggers//00_scripted_triggers.txt"};
  for (const auto &filename : filenames) {
    auto content = pU::readFile(gamePath + filename);
    auto blocks =
        Rpx::Parsing::getOuterBlocks(pU::getLines(gamePath + filename));
    // for (const auto &block : blocks) {
    //   // if (block.content.contains("JAP")) {
    //   //   Rpx::Parsing::removeSurroundingBracketBlockFromLineBreak(content,
    //   // block.content);
    //   //   std::cout << "Removing: " << block.content << std::endl;
    //   // }
    // }
    pU::writeFile(modPath + filename, content);
  }
}

void tutorials(const std::string &path) {
  pU::writeFile(path, "tutorial = { }");
}

void compatibilityHistory(const std::string &path, const std::string &hoiPath,
                          bool retainReferenceCountry) {
  Logging::logLine("HOI4 Parser: History: Writing Compatibility Files");
  const std::filesystem::path hoiDir{hoiPath + "/history/countries/"};
  Logging::logLine("HOI4 Parser: History: Reading Files from " +
                   hoiDir.string());
  const std::filesystem::path modDir{path};

  auto emptyContent = pU::readFile(Fwg::Cfg::Values().resourcePath +
                                   "hoi4/history/emptyTemplate.txt");

  for (auto const &dir_entry : std::filesystem::directory_iterator{hoiDir}) {
    std::string pathString = dir_entry.path().string();
    std::string filename = dir_entry.path().filename().string();
    if (filename[0] == '.')
      continue;
    if (!retainReferenceCountry) {
      pU::writeFile(path + filename,
                    "# No starting country history in this export.\n");
      continue;
    }
    auto content = pU::readFile(pathString);
    while (content.find("start_resistance = yes") != std::string::npos) {
      Rpx::Parsing::removeSurroundingBracketBlockFromLineBreak(
          content, "start_resistance = yes");
    }
    Rpx::Parsing::replaceLine(content,
                              "capital =", "capital = " + std::to_string(1));
    // make sure we correct a bad replacement. Ugly
    Rpx::Parsing::replaceLine(content, "set_capital = 1", "set_capital = {");
    Rpx::Parsing::replaceLine(content,
                              "SWI_find_biggest_fascist_neighbor = yes", "");
    Rpx::Parsing::removeLine(content, "create_faction_from_template");
    Rpx::Parsing::removeLine(content, "add_to_faction");
    auto blocks = Rpx::Parsing::getOuterBlocks(pU::getLines(pathString));
    for (auto &block : blocks) {
      if (block.content.contains("declare_war_on")) {
        Rpx::Parsing::removeSurroundingBracketBlockFromLineBreak(content,
                                                                 block.content);
      }
      if (block.content.contains("random_list")) {
        Rpx::Parsing::removeSurroundingBracketBlockFromLineBreak(content,
                                                                 block.content);
      }
      if (block.name.contains("1939.1.1")) {
        Rpx::Parsing::removeSurroundingBracketBlockFromLineBreak(content,
                                                                 block.content);
      }
    }
    std::smatch m;
    do {
      if (std::regex_search(
              content, m,
              std::regex("\\s([1-9]|[1-9][0-9]|[1-9][0-9][0-9]|[1-9][0-9][0-9]["
                         "0-9])\\s?\\s?=\\s?\\s?\\{")))
        Rpx::Parsing::removeBracketBlockFromKey(content, m[0]);
    } while (m.size());
    // remove tokens that crash the mod, as in country history states are
    // referenced by IDs. If there is no state with such an ID in game,
    // the game crashes otherwise
    auto lines = pU::getTokens(content, '\n');
    for (auto &line : lines) {
      auto tokens = pU::getTokens(line, '=');
      if (tokens.size()) {
        Rpx::Parsing::removeCharacter(tokens[0], ' ');
        if (Fwg::Utils::isInt(tokens[0])) {
          auto tokenRemove = tokens[0];
          Rpx::Parsing::removeBracketBlockFromKey(content, tokenRemove);
        }
      }
    }
    // for any country but PRC, we write the empty content
    if (!filename.contains("PRC")) {
      pU::writeFile(path + filename, emptyContent);
    } else {
      pU::writeFile(path + filename, content);
    }
  }
}

void copyDescriptorFile(const std::string &sourcePath,
                        const std::string &destPath,
                        const std::string &modsDirectory,
                        const std::string &modName) {
  auto descriptorText = pU::readFile(sourcePath);
  Rpx::Parsing::replaceOccurences(descriptorText, "templateName", modName);
  auto modText{descriptorText};
  Rpx::Parsing::replaceOccurences(descriptorText, "templatePath", "");
  pU::writeFile(destPath + "/descriptor.mod", descriptorText);
  Rpx::Parsing::replaceOccurences(
      modText, "templatePath",
      Fwg::Utils::varsToString("path=\"", destPath, "\""));
  pU::writeFile(modsDirectory + "/" + modName + ".mod", modText);
}

namespace Compatibility {
void compatibilityFactionMechanics(const std::string &path) {

  try {
    std::filesystem::copy(
        Fwg::Cfg::Values().resourcePath + "hoi4/common/factions", path,
        std::filesystem::copy_options::overwrite_existing |
            std::filesystem::copy_options::recursive);
  } catch (const std::filesystem::filesystem_error &e) {
    Fwg::Utils::Logging::logLine(e.what());
  }
}
void compatibilityNationalFocus(const std::string &path,
                                const std::string &hoiPath) {

  Logging::logLine(
      "HOI4 Parser: National Focus: Cleaning compatibility blocks");

  const std::filesystem::path focusDir{hoiPath + "/common/national_focus//"};
  Logging::logLine("HOI4 Parser: National Focus: Reading Files from " +
                   focusDir.string());

  for (auto const &dir_entry : std::filesystem::directory_iterator{focusDir}) {

    std::string pathString = dir_entry.path().string();
    std::string filename = dir_entry.path().filename().string();
    if (filename[0] == '.' || filename.contains("titlebar"))
      continue;

    auto content = pU::readFile(pathString);

    Rpx::Parsing::replaceLines(content, "#", "");

    static const std::vector<std::string> focusKeys{
        "bypass =", "available =", "completion_reward ="};

    for (const auto &k : focusKeys)
      Rpx::Parsing::clearAllBracketBlockContents(content, k);

    // normalizeEmptyLines(content);

    pU::writeFile(path + filename, content);
  }
}

} // namespace Compatibility

namespace Localisation {

void decisionNames(const std::string &path,
                   const std::map<std::string, std::string> &decisionNames) {
  Logging::logLine("HOI4 Parser: Localisation: Writing Decision Names");
  std::string content = "l_language:\n";
  for (auto &decision : decisionNames) {
    content += " " + decision.first + ":0 \"" + decision.second + "\"\n";
  }
  Detail::localisationWrite(path + "rpx_decisions_l_language.yml", content,
                            true);
}

void countryNames(const std::string &path, const CountryMap &countries,
                  const Arda::Names::NameData &nData) {
  Logging::logLine("HOI4 Parser: Localisation: Writing Country Names");
  std::string content = "l_language:\n";
  std::vector<Arda::Utils::Ideology> ideologies{
      Arda::Utils::Ideology::FASCISM, Arda::Utils::Ideology::COMMUNISM,
      Arda::Utils::Ideology::NEUTRALITY, Arda::Utils::Ideology::DEMOCRATIC};

  for (const auto &country : countries) {
    for (const auto &ideology : ideologies) {
      auto ideologyName = NameGeneration::modifyWithIdeology(
          ideology, country->name, country->adjective, nData);
      auto ideologyString = Arda::Utils::ideologyToString.at(ideology);
      content += " " + country->tag + "_" + ideologyString + ":0 \"" +
                 ideologyName + "\"\n";
      content += " " + country->tag + "_" + ideologyString + "_DEF:0 \"" +
                 ideologyName + "\"\n";
      ;
      content += " " + country->tag + "_" + ideologyString + "_ADJ:0 \"" +
                 country->adjective + "\"\n";
      ;
    }
  }
  Detail::localisationWrite(path + "countries_l_language.yml", content, true);
}

void stateNames(const std::string &path, const CountryMap &countries) {
  std::vector<std::shared_ptr<Region>> states;
  for (const auto &country : countries)
    states.insert(states.end(), country->hoi4Regions.begin(),
                  country->hoi4Regions.end());
  stateNames(path, states);
}
void stateNames(const std::string &path,
                const std::vector<std::shared_ptr<Region>> &states) {
  Logging::logLine("HOI4 Parser: Localisation: Writing State Names");
  std::string content = "l_language:\n";

  for (const auto &region : states) {
    content += " STATE_" + std::to_string(region->ID + 1) + ":0 \"" +
               Arda::Language::capitalisedWord(region->name) + "\"\n";
  }
  Detail::localisationWrite(path + "state_names_l_language.yml", content, true);
}

void strategicRegionNames(
    const std::string &path,
    const std::vector<std::shared_ptr<Arda::SuperRegion>> &strategicRegions) {
  Logging::logLine("HOI4 Parser: Map: Naming the Regions");
  std::string content = "l_language:\n";
  for (auto i = 0; i < strategicRegions.size(); i++) {
    content += Fwg::Utils::varsToString(
        " STRATEGICREGION_", i, ":0 \"",
        Arda::Language::capitalisedWord(strategicRegions[i]->name), "\"\n");
  }
  Detail::localisationWrite(path + "strategic_region_names_l_language.yml",
                            content, true);
}

void victoryPointNames(const std::string &path,
                       const std::vector<std::shared_ptr<Region>> &regions) {
  Logging::logLine("HOI4 Parser: Map: Naming the Regions");
  std::string content = "l_language:\n";
  for (auto region : regions) {
    for (auto vp : region->victoryPointsMap) {
      content += Fwg::Utils::varsToString(
          " VICTORY_POINTS_", vp.first + 1, ":0 \"",
          vp.second->location ? vp.second->location->name : "Unnamed", "\"\n");
    }
  }
  Detail::localisationWrite(path + "victory_points_l_language.yml", content,
                            true);
}

void predefinedLocalisation(const std::string &path) {
  // take folder from path/localisation/english, and copy it to all languages in
  // path/localisation, replacing the language in the filename with the language
  // of the folder
  Logging::logLine(
      "HOI4 Parser: Localisation: Copying Predefined Localisation");
  std::filesystem::path sourceDir{Fwg::Cfg::Values().resourcePath +
                                  "/hoi4/localisation/english/"};

  for (const auto &dir_entry : std::filesystem::directory_iterator{sourceDir}) {
    std::string pathString = dir_entry.path().string();
    std::string filename = dir_entry.path().filename().string();
    if (filename[0] == '.' || filename.contains("rpx_tree"))
      continue;
    auto content = pU::readFile(pathString);
    // Strip UTF-8 BOM if present
    if (content.size() >= 3 && (unsigned char)content[0] == 0xEF &&
        (unsigned char)content[1] == 0xBB && (unsigned char)content[2] == 0xBF)
      content = content.substr(3);
    for (const auto &language : std::vector<std::string>{
             "braz_por", "english", "french", "german", "japanese", "korean",
             "polish", "russian", "simp_chinese", "spanish"}) {
      auto newFilename = std::regex_replace(filename, std::regex("l_english"),
                                            "l_" + language);
      // also replace the language in the content, if it is specified in the
      // content
      auto modifiedContent =
          std::regex_replace(content, std::regex("l_english"), "l_" + language);
      pU::writeFile(path + language + "/" + newFilename, modifiedContent, true);
    }
  }
}

void focusTreeLocalisation(
    const std::string &path,
    const std::vector<std::shared_ptr<Hoi4Country>> &countries) {
  Logging::logLine(
      "HOI4 Parser: Localisation: Generating Focus Tree Localisation");
  std::string sourceDir =
      Fwg::Cfg::Values().resourcePath + "/hoi4/localisation/english/";

  // Combine all rpx_tree_* files into one block, stripping l_english
  // headers
  std::string base;
  bool first = true;
  for (auto &entry : std::filesystem::directory_iterator(sourceDir)) {
    std::string name = entry.path().filename().string();
    if (name.find("rpx_tree_") != 0)
      continue;
    auto content = pU::readFile(entry.path().string());
    // Strip UTF-8 BOM if present
    if (content.size() >= 3 && (unsigned char)content[0] == 0xEF &&
        (unsigned char)content[1] == 0xBB && (unsigned char)content[2] == 0xBF)
      content = content.substr(3);
    // Remove the first line (l_english:) from each file except the first
    auto nl = content.find('\n');
    if (!first && nl != std::string::npos)
      content = content.substr(nl + 1);
    base += content + "\n";
    first = false;
  }
  if (base.empty()) {
    Logging::logLine("  No rpx_tree_* files found");
    return;
  }

  for (auto &country : countries) {
    std::string content = base;
    std::string tag = country->tag;
    // Rewrite entry keys only; shared tooltip references in values stay intact.
    content = std::regex_replace(
        content, std::regex("(^|\\n)([ \\t]*)(rpx_\\w+)([ \\t]*:)"),
        "$1$2$3_" + tag + "$4");
    // Keep the description suffix after the tagged focus ID.
    content = std::regex_replace(
        content,
        std::regex("(^|\\n)([ \\t]*)(rpx_\\w+)_desc_" + tag + "([ \\t]*:)"),
        "$1$2$3_" + tag + "_desc$4");
    for (const auto &language : std::vector<std::string>{
             "braz_por", "english", "french", "german", "japanese", "korean",
             "polish", "russian", "simp_chinese", "spanish"}) {
      auto translated = std::regex_replace(content, std::regex("l_english:"),
                                           "l_" + language + ":");
      pU::writeFile(path + language + "/" + tag + "_focus_l_" + language +
                        ".yml",
                    translated, true);
    }
  }
}

} // namespace Localisation
} // namespace Writing

namespace Reading {
// reads a text file containing colour->tag relations
// reads a bmp containing colours
Fwg::Utils::ColourTMap<std::string> readColourMapping(const std::string &path) {
  Fwg::Utils::ColourTMap<std::string> colourMap;
  auto mappings = pU::readFile(path + "/common/countries/colors.txt");
  std::string countryColour;
  do {
    countryColour = Rpx::Parsing::removeSurroundingBracketBlockFromLineBreak(
        mappings, "color =");
    if (countryColour.size() > 10) {
      auto tag = countryColour.substr(1, 3);
      auto colourString = pU::getValue(countryColour, "color_ui");
      auto hsv = Rpx::Parsing::getBracketBlockContent(colourString, "hsv");
      std::vector<int> rgb(3);
      if (colourString.find("rgb") != std::string::npos) {
        rgb = Rpx::Parsing::getNumberBlock(colourString, "rgb");
      } else if (hsv.size()) {
        auto hsvd = pU::getTokens(hsv, ' ');
        for (int i = 0; i < hsvd.size(); i++) {
          if (!hsvd[i].size())
            hsvd.erase(hsvd.begin() + i);
        }

        std::vector<double> hsvv;
        hsvv.push_back(std::stod(hsvd[0]) * 360.0);
        hsvv.push_back(std::stod(hsvd[1]));
        hsvv.push_back(std::stod(hsvd[2]));
        auto C = hsvv[2] * hsvv[1];
        // C � (1 - |(H / 60�) mod 2 - 1|)
        auto X = C * (1.0 - abs(std::fmod((hsvv[0] / 60), 2.0) - 1.0));
        auto m = hsvv[2] - C;
        //  ((R'+m)�255, (G'+m)�255, (B'+m)�255)
        rgb[0] = static_cast<int>((C + m) * 255.0) % 255;
        rgb[1] = static_cast<int>((X + m) * 255.0) % 255;
        rgb[2] = static_cast<int>((0.0 + m) * 255.0) % 255;

        if (hsvv[0] < 60) {
        } else if (hsvv[0] < 120) {
          std::swap(rgb[1], rgb[0]);
        } else if (hsvv[0] < 180) {
          std::swap(rgb[2], rgb[0]);
          std::swap(rgb[2], rgb[1]);
        } else if (hsvv[0] < 240) {
          std::swap(rgb[2], rgb[0]);
        } else if (hsvv[0] < 300) {
          std::swap(rgb[0], rgb[1]);
          std::swap(rgb[1], rgb[2]);
        } else {
          std::swap(rgb[1], rgb[2]);
        }
      }
      Fwg::Gfx::Colour colour{std::vector<int>{rgb[2], rgb[1], rgb[0]}};
      while (colourMap.contains(colour)) {
        // duplicate country colour
        colour++;
      }
      colourMap.setValue(colour, tag);
    }
  } while (countryColour.size());
  return colourMap;
}
// states are where tags are written down, expressing ownership of the map
// read them in from path, map province IDs against states
void readStates(const std::string &path, Fwg::Areas::AreaData &areaData) {
  using namespace Rpx::Parsing;
  // auto states = pU::readFilesInDirectory(path + "/history/states");

  // Fwg::Utils::ColourTMap<Fwg::Areas::Region> stateColours;
  // hoi4Gen->ardaRegions.clear();
  // hoi4Gen->countries.clear();
  // stateColours.clear();

  // for (auto &state : states) {
  //   Fwg::Areas::Region reg;
  //   auto tag = pU::getValue(state, "owner");
  //   reg.ID = std::stoi(pU::getValue(state, "id")) - 1;
  //   removeCharacter(tag, ' ');
  //   // reg->owner = tag;
  //   auto readIDs = getNumberBlockMultiDelim(state, "provinces");
  //   for (auto id : readIDs) {
  //     // reg->ardaProvinces.push_back(hoi4Gen.ardaProvinces[id - 1]);
  //     reg.provinces.push_back(hoi4Gen->ardaProvinces[id - 1]);
  //     // hoi4Gen.ardaProvinces[id - 1]->regionID = reg.ID;
  //   }

  //  Fwg::Gfx::Colour colour;
  //  // pick a random, but unique colour
  //  do {
  //    colour.randomize();
  //  } while (stateColours.find(colour));
  //  reg.colour = colour;
  //  // hoi4Gen.ardaRegions.push_back(reg);
  //  stateColours.setValue(reg.colour, reg);
  //  hoi4Gen->areaData.regions.push_back(reg);
  //}

  // std::sort(hoi4Gen->areaData.regions.begin(),
  // hoi4Gen->areaData.regions.end(),
  //           [](auto l, auto r) { return l < r; });
  // Fwg::Gfx::regionMap(hoi4Gen->areaData.regions, hoi4Gen->areaData.provinces,
  //                     hoi4Gen->regionMap);
  //  for (auto &region : hoi4Gen.ardaRegions) {
  //    if (hoi4Gen.countries.find(region->owner) != hoi4Gen.countries.end())
  //    {
  //      hoi4Gen.countries.at(region->owner)->ownedRegions.push_back(region);
  //    } else {
  //      Country c;
  //      c.tag = region->owner;
  //      c.ownedRegions.push_back(region);
  //      hoi4Gen.countries.insert({c.tag, std::make_shared<Country>(c)});
  //    }
  //  }
  //  Fwg::Gfx::Image regionMap(5632, 2048, 24);
  //  Fwg::Gfx::regionMap(hoi4Gen->areaData.regions,
  //  hoi4Gen->areaData.provinces,
  //                     regionMap);
  //  Fwg::Gfx::Bmp::save(regionMap, path + "/map/regions.bmp");
}
// get the bmp file info and extract the respective IDs from definition.csv
std::vector<Fwg::Areas::Province> readProvinceMap(const std::string &path) {
  using namespace Rpx::Parsing;
  auto &cfg = Fwg::Cfg::Values();
  auto provMap = Fwg::IO::Reader::readGenericImage(path + "map/provinces.bmp",
                                                   cfg.imageReadContext());
  auto definition = pU::getLines(path + "map/definition.csv");
  Fwg::Utils::ColourTMap<Fwg::Areas::Province> provinces;
  for (const auto &line : definition) {
    auto nums = Arda::Parsing::getNumbers(line, ';', {0, 1, 2, 3});
    provinces.setValue({static_cast<unsigned char>(nums[1]),
                        static_cast<unsigned char>(nums[2]),
                        static_cast<unsigned char>(nums[3])},
                       {nums[0],
                        {static_cast<unsigned char>(nums[1]),
                         static_cast<unsigned char>(nums[2]),
                         static_cast<unsigned char>(nums[3])},
                        false});
  }
  std::vector<Fwg::Areas::Province> retProvs(definition.size());
  for (auto i = 0; i < provMap.imageData.size(); i++) {
    const auto colour = provMap[i];
    provinces[colour].pixels.push_back(i);
    retProvs[provinces[colour].ID].pixels.push_back(i);
  }
  return retProvs;
}
void readAirports(const std::string &path,
                  std::vector<std::shared_ptr<Region>> &regions) {
  Logging::logLine("HOI4 Parser: Map: Watching Planes");
  auto list = pU::getLines(path + "/map/airports.txt");
  for (const auto &entry : list) {
    auto tokens = pU::getTokens(entry, '=');
    if (tokens.size() == 2) {
      auto ID = std::stoi(tokens[0]);
      // ignore all entries if the region doesn't exist
      if (ID < regions.size() + 1) {
        Rpx::Parsing::removeSpecials(tokens[1]);
        auto provID = std::stoi(tokens[1]);
        regions[ID - 1]->airport = provID - 1;
      }
    }
  }
}

void readBuildings(const std::string &path,
                   std::vector<std::shared_ptr<Region>> &regions) {
  Logging::logLine("HOI4 Parser: Map: Observing Infrastructure");
  auto content = pU::getLines(path + "/map/buildings.txt");
  for (const auto &line : content) {
    Arda::Utils::Building building;
    auto tokens = pU::getTokens(line, ';');
    auto stateID = std::stoi(tokens[0]) - 1;

    if (stateID < regions.size()) {
      building.name = tokens[1];
      building.relativeID = std::stoi(tokens[6]);
      building.position = Arda::Utils::strToPos(tokens, {2, 3, 4, 5});
      regions[stateID]->buildings.push_back(building);
    }
  }
}

std::vector<std::shared_ptr<Hoi4Country>>
readCountries(const std::string &path) {
  std::vector<std::shared_ptr<Hoi4Country>> countries;
  auto countryList =
      pU::getLines(path + "/common/country_tags//00_countries.txt");
  auto bList = pU::getLines(path + "/common/country_tags//01_countries.txt");
  countryList.insert(countryList.end(), bList.begin(), bList.end());
  for (auto &line : countryList) {
    if (line.size() > 3) {
      auto tag = line.substr(0, 3);
      auto name = pU::getValue(line, "=");
      // Hoi4Country hc;
      // hc.tag = tag;
      // hc.name = name;
    }
  }

  return countries;
}

std::vector<std::vector<std::string>> readDefinitions(const std::string &path) {
  auto list = pU::getLinesByID(path);
  return list;
}
void readProvinces(const std::string &inPath, const std::string &mapName,
                   Fwg::Areas::AreaData &areaData) {
  Logging::logLine("HOI4 Parser: Map: Studying the land");
  auto provMap = Fwg::IO::Reader::readGenericImage(
      inPath + "map/" + mapName, Fwg::Cfg::Values().imageReadContext());
  auto heightMap =
      Fwg::IO::Reader::readGenericImage(inPath + "map/" + "heightmap" + ".bmp",
                                        Fwg::Cfg::Values().imageReadContext());
  auto list = readDefinitions(inPath + "map/definition.csv");
  // now map definitions to read in IDs
  for (auto &line : list) {
    if (line.size()) {
      auto tokens = pU::getTokens(line[0], ';');
      auto ID = std::stoi(tokens[0]) - 1;
      if (ID == -1)
        continue;
      auto r = static_cast<unsigned char>(std::stoi(tokens[1]));
      auto g = static_cast<unsigned char>(std::stoi(tokens[2]));
      auto b = static_cast<unsigned char>(std::stoi(tokens[3]));
      std::shared_ptr<Fwg::Areas::Province> p =
          std::make_shared<Fwg::Areas::Province>();
      p->ID = ID;
      p->colour = {r, g, b};
      if (tokens[4] == "lake") {
        p->areaType = Areas::AreaType::Lake;
      }
      if (p->isLake()) {
        p->areaTypeAdjacency = Fwg::Areas::AreaTypeAdjacencyFlags::None;
      }
      p->continent->ID = stoi(tokens[7]) - 1;
      areaData.provinceColourMap.setValue(p->colour, p);
      areaData.provinces.push_back(p);
    }
  }
  // call it with special idsort bool to make sure we sort by ID only this
  // time
  // Fwg::Areas::Provinces::loadProvinces(
  //    terrainData, climateData, provMap, areaData.provinces,
  //    areaData.provinceColourMap, areaData.segments, areaData.landBodies, );
}
void readRocketSites(const std::string &path,
                     std::vector<std::shared_ptr<Region>> &regions) {
  Logging::logLine("HOI4 Parser: Map: Scanning for rockets");
  auto list = pU::getLines(path + "/map/rocketsites.txt");
  for (const auto &entry : list) {
    auto tokens = pU::getTokens(entry, '=');
    if (tokens.size() == 2) {
      auto ID = std::stoi(tokens[0]);
      if (ID < regions.size() + 1) {
        Rpx::Parsing::removeSpecials(tokens[1]);
        auto provID = std::stoi(tokens[1]);
        regions[ID - 1]->rocketsite = provID - 1;
      }
    }
  }
}
void readSupplyNodes(const std::string &path,
                     std::vector<std::shared_ptr<Region>> &regions) {
  Logging::logLine("HOI4 Parser: Map: Stealing from logistics hub");
  auto list = pU::getLines(path + "/map/supply_nodes.txt");
  for (const auto &entry : list) {
    auto tokens = pU::getTokens(entry, '=');
    if (tokens.size() == 2) {
      auto ID = std::stoi(tokens[0]);
      if (ID < regions.size() + 1) {
        Rpx::Parsing::removeSpecials(tokens[1]);
        auto provID = std::stoi(tokens[1]);
        regions[ID - 1]->supplyNode = provID - 1;
      }
    }
  }
}
void readWeatherPositions(const std::string &path,
                          std::vector<std::shared_ptr<Region>> &regions) {
  Logging::logLine("HOI4 Parser: Map: Observing the Weather");
  auto content = pU::getLines(path + "/map/weatherpositions.txt");
  for (const auto &line : content) {
    Arda::Utils::WeatherPosition weather;
    auto tokens = pU::getTokens(line, ';');
    weather.position = Arda::Utils::strToPos(tokens, {1, 2, 3, 3});
    weather.effectSize = tokens[4];
    auto stateID = std::stoi(tokens[0]) - 1;
    if (stateID < regions.size())
      regions[stateID]->weatherPosition = weather;
  }
}
} // namespace Reading

} // namespace Rpx::Hoi4::Parsing
