#include "hoi4/Hoi4FactionGen.h"
#include <algorithm>
#include <boost/property_tree/json_parser.hpp>
#include <cstdint>
#include <set>
#include <stdexcept>

namespace Rpx::Hoi4 {
namespace {
int activeCountries(const Hoi4Data &data) {
  return static_cast<int>(std::count_if(
      data.hoi4Countries.begin(), data.hoi4Countries.end(),
      [](const auto &country) { return !country->ownedRegions.empty(); }));
}
bool generated(const Faction &faction) {
  return faction.faction_template.starts_with("rpx_generated_faction_");
}
std::string escaped(std::string value) {
  std::string result;
  for (char c : value) {
    if (c == '\n' || c == '\r')
      c = ' ';
    if (c == '\\' || c == '"')
      result += '\\';
    result += c;
  }
  return result;
}
uint64_t nameHash(const std::string &value) {
  uint64_t hash = 14695981039346656037ull;
  for (unsigned char c : value) {
    hash ^= c;
    hash *= 1099511628211ull;
  }
  return hash;
}
std::string ideologyName(Arda::Utils::Ideology ideology) {
  using Arda::Utils::Ideology;
  switch (ideology) {
  case Ideology::DEMOCRATIC:
    return "democratic";
  case Ideology::COMMUNISM:
    return "communism";
  case Ideology::FASCISM:
    return "fascism";
  default:
    return "neutrality";
  }
}
std::map<std::string, std::string> nameAnchors(const Hoi4Country &country) {
  const auto base = country.name.empty() ? country.tag : country.name;
  std::string capital = base, region = base;
  double best = -1;
  for (const auto &state : country.hoi4Regions) {
    if (state->ID != country.capitalRegionID)
      continue;
    if (!state->name.empty())
      region = state->name;
    for (const auto &[id, vp] : state->victoryPointsMap)
      if (vp && vp->location && !vp->location->name.empty()) {
        const auto score = id == country.capitalProvinceID ? 1e9 : vp->amount;
        if (score > best) {
          best = score;
          capital = vp->location->name;
        }
      }
  }
  return {{"country", base},
          {"adjective", country.adjective.empty() ? base : country.adjective},
          {"capital", capital},
          {"region", region}};
}
std::string expandName(const std::string &pattern,
                       const std::map<std::string, std::string> &anchors) {
  std::string result;
  for (size_t i = 0; i < pattern.size(); ++i) {
    if (pattern[i] != '{') {
      result += pattern[i];
      continue;
    }
    const auto end = pattern.find('}', i);
    const auto token = pattern.substr(i + 1, end - i - 1);
    if (end == std::string::npos || !anchors.contains(token))
      throw std::runtime_error("Unsupported faction-name placeholder: " +
                               pattern);
    result += anchors.at(token);
    i = end;
  }
  return result;
}
std::vector<std::string> countryNames(const Hoi4Country &country,
                                      const std::string &ideology,
                                      const FactionNameCatalogue &catalogue,
                                      std::set<std::string> &used) {
  auto patterns = catalogue.patterns.at(ideology);
  const auto prefix = country.tag + ":" + ideology + ":";
  std::sort(
      patterns.begin(), patterns.end(), [&](const auto &a, const auto &b) {
        const auto left = nameHash(prefix + a), right = nameHash(prefix + b);
        return left == right ? a < b : left < right;
      });
  std::vector<std::string> result;
  const auto anchors = nameAnchors(country);
  for (int i = 0; i < 8; ++i) {
    const auto proposed = expandName(patterns.at(i), anchors);
    auto value = proposed;
    if (used.contains(value))
      value += " - " + anchors.at("country");
    const auto disambiguated = value;
    int serial = 2;
    while (used.contains(value))
      value = disambiguated + " " + std::to_string(serial++);
    used.insert(value);
    result.push_back(value);
  }
  return result;
}
} // namespace
FactionNameCatalogue loadFactionNameCatalogue(const std::string &path) {
  try {
    boost::property_tree::ptree tree;
    boost::property_tree::read_json(path, tree);
    FactionNameCatalogue result;
    const std::map<std::string, std::string> placeholders{
        {"country", "Country"},
        {"adjective", "Adjective"},
        {"capital", "Capital"},
        {"region", "Region"}};
    for (const auto &ideology :
         {"democratic", "communism", "fascism", "neutrality"}) {
      std::set<std::string> unique;
      for (const auto &[key, value] : tree.get_child(ideology)) {
        const auto &text = value.data();
        if (!key.empty() || !value.empty() || text.empty() ||
            text.find_first_of("[]\r\n") != std::string::npos)
          throw std::runtime_error(
              std::string(ideology) +
              ": expected single-line patterns without runtime scopes");
        expandName(text, placeholders);
        if (!unique.insert(text).second)
          throw std::runtime_error(std::string(ideology) +
                                   ": duplicate pattern");
        result.patterns[ideology].push_back(text);
      }
      if (unique.size() < 8)
        throw std::runtime_error(std::string(ideology) +
                                 ": at least eight patterns required");
    }
    return result;
  } catch (const std::exception &error) {
    throw std::runtime_error("Faction name catalogue " + path + ": " +
                             error.what());
  }
}

FactionFoundingScripts
generateFactionFoundingScripts(const Hoi4Data &data,
                               const FactionNameCatalogue &catalogue) {
  FactionFoundingScripts out;
  out.localisation = "l_language:\n";
  out.effects = "rpx_create_named_faction = {\n";
  std::set<std::string> used;
  for (const auto &faction : data.factions)
    used.insert(faction->name);
  auto countries = data.hoi4Countries;
  std::sort(countries.begin(), countries.end(),
            [](const auto &a, const auto &b) { return a->tag < b->tag; });
  for (const auto &country : countries) {
    if (country->ownedRegions.empty())
      continue;
    out.effects += "if = { limit = { tag = " + country->tag + " }\n";
    for (const auto &ideology :
         {"democratic", "communism", "fascism", "neutrality"}) {
      const auto names = countryNames(*country, ideology, catalogue, used);
      out.effects +=
          "if = { limit = { has_government = " + std::string(ideology) +
          " } random_list = {\n";
      for (int i = 0; i < 8; ++i) {
        const auto key = "rpx_founded_" + country->tag + "_" + ideology + "_" +
                         std::to_string(i + 1);
        out.effects +=
            "1 = { create_faction_from_template = { template = rpx_founded_" +
            std::string(ideology) + " name = " + key + " } }\n";
        out.localisation += " " + key + ":0 \"" + escaped(names[i]) + "\"\n";
      }
      out.effects += "} }\n";
    }
    out.effects += "}\n";
  }
  out.effects += "}\n";
  for (const auto &ideology :
       {"democratic", "communism", "fascism", "neutrality"}) {
    const auto type = std::string(ideology);
    const auto key = "rpx_founded_" + type;
    const auto icon = type == "fascism" ? "GFX_faction_logo_generic_fascist"
                      : type == "democratic"
                          ? "GFX_faction_logo_generic_democratic"
                      : type == "communism" ? "GFX_faction_logo_generic_14"
                                            : "GFX_faction_logo_generic";
    const auto manifest =
        type == "fascism"     ? "faction_manifest_regional_expansionism"
        : type == "communism" ? "faction_manifest_spread_of_communism"
                              : "faction_manifest_protector_of_peace";
    out.templates +=
        key + " = { name = " + key + "_default icon = " + icon +
        " manifest = " + manifest +
        " can_leader_join_other_factions = no "
        "visible = { always = no } default_rules = { "
        "rpx_joining_rule_compatible change_leader_rule_industry } }\n";
    out.localisation += " " + key + "_default:0 \"Founding Charter\"\n";
  }
  return out;
}
void generateFactionIdentity(
    Faction &faction, const Hoi4Country &leader,
    const std::vector<std::shared_ptr<Faction>> &existing) {
  using Arda::Utils::Ideology;
  const auto catalogue = loadFactionNameCatalogue(
      Fwg::Cfg::Values().resourcePath + "hoi4/factions/names.json");
  std::set<std::string> used;
  for (const auto &other : existing)
    used.insert(other->name);
  faction.name =
      countryNames(leader, ideologyName(faction.ideology), catalogue, used)
          .front();
  faction.faction_template = "rpx_generated_faction_" + leader.tag;
  if ((faction.ideology == Ideology::DEMOCRATIC ||
       faction.ideology == Ideology::NEUTRALITY) &&
      leader.civilianIndustry > leader.armsFactories)
    faction.faction_template += "_industrial";
}

std::string factionDefinitions(const Hoi4Data &data) {
  std::string result = "# Generated scenario factions\n";
  for (const auto &faction : data.factions) {
    if (!generated(*faction))
      continue;
    using Arda::Utils::Ideology;
    const bool expansionist = faction->ideology == Ideology::FASCISM;
    const bool communist = faction->ideology == Ideology::COMMUNISM;
    const auto manifest = expansionist
                              ? "faction_manifest_regional_expansionism"
                          : communist ? "faction_manifest_spread_of_communism"
                          : faction->faction_template.ends_with("_industrial")
                              ? "faction_manifest_strategic_resource_control"
                              : "faction_manifest_protector_of_peace";
    const auto icon = expansionist ? "GFX_faction_logo_generic_fascist"
                      : faction->ideology == Ideology::DEMOCRATIC
                          ? "GFX_faction_logo_generic_democratic"
                      : communist ? "GFX_faction_logo_generic_14"
                                  : "GFX_faction_logo_generic";
    result +=
        faction->faction_template +
        " = {\n name = " + faction->faction_template +
        "_name\n icon = " + icon + "\n manifest = " + manifest +
        "\n can_leader_join_other_factions = no\n visible = { always = no }\n"
        " default_rules = {\n rpx_joining_rule_compatible\n "
        "change_leader_rule_industry\n";
    if (!expansionist && !communist)
      result += " joining_rule_has_no_offensive_war\n";
    result += " }\n";
    if (activeCountries(data) >= 5)
      result += " goals = { " + faction->faction_template + "_growth }\n";
    result += "}\n";
  }
  return result;
}
std::string factionGoalDefinitions(const Hoi4Data &data) {
  const auto target = std::clamp(activeCountries(data) / 8, 2, 5);
  std::string result;
  if (activeCountries(data) < 5)
    return result;
  for (const auto &faction : data.factions) {
    if (!generated(*faction))
      continue;
    result += faction->faction_template +
              "_growth = {\n name = rpx_growth_name\n"
              " description = rpx_growth_desc\n category = short_term\n"
              " group = FOCUS_FILTER_POLITICAL_CHARACTER\n"
              " completed = { num_faction_members > " +
              std::to_string(target - 1) +
              " }\n complete_effect = { add_faction_power_projection = 50 "
              "add_faction_initiative = 1 }\n"
              " ai_will_do = { base = 1 }\n}\n";
  }
  return result;
}
std::string factionLocalisation(const Hoi4Data &data) {
  std::string result =
      "l_language:\n rpx_growth_name:0 \"Expand the Alliance\"\n "
      "rpx_growth_desc:0 \"Build a broader coalition of nations.\"\n";
  for (const auto &faction : data.factions)
    if (generated(*faction))
      result += " " + faction->faction_template + "_name:0 \"" +
                escaped(faction->name) + "\"\n";
  return result;
}
} // namespace Rpx::Hoi4
