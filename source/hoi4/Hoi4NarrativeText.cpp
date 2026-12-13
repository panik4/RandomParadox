#include "hoi4/Hoi4NarrativeText.h"
#include <boost/property_tree/json_parser.hpp>
#include <cstdint>
#include <iterator>
#include <stdexcept>

namespace Rpx::Hoi4 {
namespace {
const std::set<std::string> tokens{"city",  "landmark",   "captor",   "owner",
                                   "loser", "captor_adj", "owner_adj"};
const std::set<std::string> features{"forest", "hills",  "mountain", "marsh",
                                     "plains", "desert", "river",    "harbour"};
void validateText(const std::string &text) {
  if (text.empty())
    throw std::runtime_error("empty text");
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '[' || text[i] == ']' || text[i] == '}')
      throw std::runtime_error("use named placeholders instead of raw scopes");
    if (text[i] != '{')
      continue;
    const auto end = text.find('}', i);
    if (end == std::string::npos ||
        !tokens.contains(text.substr(i + 1, end - i - 1)))
      throw std::runtime_error("unsupported or incomplete placeholder");
    i = end;
  }
}
std::vector<std::string> texts(const boost::property_tree::ptree &tree,
                               const std::string &key) {
  std::vector<std::string> result;
  for (const auto &[name, value] : tree.get_child(key)) {
    if (!name.empty() || !value.empty())
      throw std::runtime_error(key + ": expected text array");
    try {
      validateText(value.data());
    } catch (const std::exception &e) {
      throw std::runtime_error(key + ": " + e.what());
    }
    result.push_back(value.data());
  }
  if (result.empty())
    throw std::runtime_error(key + ": empty collection");
  return result;
}
uint64_t stableHash(const std::string &value) {
  uint64_t hash = 14695981039346656037ull;
  for (unsigned char c : value) {
    hash ^= c;
    hash *= 1099511628211ull;
  }
  return hash;
}
const std::string &pick(const std::vector<std::string> &values,
                        const std::string &key) {
  return values.at(stableHash(key) % values.size());
}
std::string expand(const std::string &text,
                   const std::map<std::string, std::string> &values) {
  std::string result;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] != '{') {
      result += text[i];
      continue;
    }
    const auto end = text.find('}', i);
    result += values.at(text.substr(i + 1, end - i - 1));
    i = end;
  }
  return result;
}
} // namespace
CityReportCatalogue loadCityReportCatalogue(const std::string &path) {
  try {
    boost::property_tree::ptree tree;
    boost::property_tree::read_json(path, tree);
    CityReportCatalogue result;
    for (const auto &kind :
         {"capital_fall", "city_fall", "capital_recovery", "city_recovery"}) {
      const auto &entry = tree.get_child(std::string("reports.") + kind);
      try {
        result.reports[kind] = {texts(entry, "titles"),
                                texts(entry, "openings"),
                                texts(entry, "closings")};
      } catch (const std::exception &e) {
        throw std::runtime_error(std::string("reports.") + kind + ": " +
                                 e.what());
      }
    }
    for (const auto &family :
         {"resistance", "withdrawal", "orderly", "confusion"}) {
      const auto &entry = tree.get_child(std::string("scenes.") + family);
      try {
        result.scenes[family] = {texts(entry, "fall"),
                                 texts(entry, "recovery")};
      } catch (const std::exception &e) {
        throw std::runtime_error(std::string("scenes.") + family + ": " +
                                 e.what());
      }
    }
    result.landmarkNames = texts(tree, "landmarks.names");
    result.landmarkTypes = texts(tree, "landmarks.types");
    // Landmark components are literal, so generated names cannot retain tokens.
    for (const auto *list : {&result.landmarkNames, &result.landmarkTypes})
      for (const auto &text : *list)
        if (text.find('{') != std::string::npos)
          throw std::runtime_error("landmarks: components must be literal");
    size_t index = 0;
    for (const auto &[key, entry] : tree.get_child("geography")) {
      const auto feature = entry.get<std::string>("requires");
      if (!features.contains(feature))
        throw std::runtime_error("geography[" + std::to_string(index) +
                                 "]: unknown requirement " + feature);
      const auto fall = entry.get<std::string>("fall");
      const auto recovery = entry.get<std::string>("recovery");
      try {
        validateText(fall);
        validateText(recovery);
      } catch (const std::exception &e) {
        throw std::runtime_error("geography[" + std::to_string(index) +
                                 "]: " + e.what());
      }
      result.geography.push_back({feature, fall, recovery});
      ++index;
    }
    if (result.geography.empty())
      throw std::runtime_error("geography: empty collection");
    for (const auto &role :
         {"owner_fall", "owner_recovery", "captor_fall", "captor_recovery",
          "observer_fall", "observer_recovery"})
      result.acknowledgements[role] =
          texts(tree, std::string("acknowledgements.") + role);
    return result;
  } catch (const std::exception &e) {
    throw std::runtime_error("City report catalogue " + path + ": " + e.what());
  }
}
CityReportText composeCityReport(const CityReportCatalogue &catalogue,
                                 const CityReportContext &context,
                                 bool recovery) {
  const auto identity = context.owner + ":" + std::to_string(context.province);
  const auto landmark =
      pick(catalogue.landmarkNames, identity + ":landmark-name") + " " +
      pick(catalogue.landmarkTypes, identity + ":landmark-type");
  auto scene = catalogue.scenes.begin();
  std::advance(scene,
               stableHash(identity + ":scene") % catalogue.scenes.size());
  const auto kind = std::string(context.capital ? "capital_" : "city_") +
                    (recovery ? "recovery" : "fall");
  const auto key = identity + ":" + kind;
  const auto &parts = catalogue.reports.at(kind);
  const std::map<std::string, std::string> values{
      {"city", context.city},
      {"landmark", landmark},
      {"captor", "[rpx_story_captor.GetNameDef]"},
      {"owner", "[rpx_story_original_owner.GetNameDef]"},
      {"loser", "[rpx_story_loser.GetNameDef]"},
      {"captor_adj", "[rpx_story_captor.GetAdjective]"},
      {"owner_adj", "[rpx_story_original_owner.GetAdjective]"}};
  auto description =
      pick(parts.openings, key + ":opening") + "\n\n" +
      pick(recovery ? scene->second.recovery : scene->second.fall,
           key + ":middle");
  std::vector<std::string> geography;
  for (const auto &fragment : catalogue.geography)
    if (context.geography.contains(fragment.requiresFeature))
      geography.push_back(recovery ? fragment.recovery : fragment.fall);
  if (!geography.empty())
    description += " " + pick(geography, key + ":geography");
  description += "\n\n" + pick(parts.closings, key + ":closing");
  auto acknowledgement = [&](const std::string &role) {
    return expand(pick(catalogue.acknowledgements.at(
                           role + (recovery ? "_recovery" : "_fall")),
                       key + ":option:" + role),
                  values);
  };
  return {expand(pick(parts.titles, key + ":title"), values),
          expand(description, values), acknowledgement("owner"),
          acknowledgement("captor"), acknowledgement("observer")};
}
} // namespace Rpx::Hoi4
