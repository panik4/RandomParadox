#include "hoi4/Hoi4MilitaryAdvisors.h"
#include <algorithm>
#include <boost/property_tree/json_parser.hpp>
#include <fstream>
#include <limits>
#include <random>
#include <set>
#include <stdexcept>

namespace Rpx::Hoi4 {
namespace {
bool identifier(const std::string &value) {
  return !value.empty() &&
         std::all_of(value.begin(), value.end(), [](unsigned char c) {
           return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '_';
         });
}
uint64_t hashText(const std::string &text) {
  uint64_t value = 14695981039346656037ull;
  for (unsigned char c : text) {
    value ^= c;
    value *= 1099511628211ull;
  }
  return value;
}
} // namespace

MilitaryAdvisorRules
loadMilitaryAdvisorRules(const std::filesystem::path &directory) {
  try {
    boost::property_tree::ptree catalogue;
    boost::property_tree::read_json((directory / "catalogue.json").string(),
                                    catalogue);
    MilitaryAdvisorRules result;
    std::set<std::string> traits;
    const std::set<std::string> slots{"army_chief", "navy_chief", "air_chief",
                                      "high_command"};
    const std::set<std::string> services{"army", "navy", "air"};
    for (const auto &[key, node] : catalogue) {
      MilitaryAdvisorRule rule;
      rule.trait = node.get<std::string>("trait");
      rule.family = node.get<std::string>("family");
      rule.slot = node.get<std::string>("slot");
      rule.service = node.get<std::string>("service");
      rule.direction = node.get<std::string>("direction");
      rule.tier = node.get<int>("tier");
      rule.amount = node.get<int>("amount");
      std::string direction;
      for (const auto &[index, preference] : node.get_child("preferences")) {
        const auto name = preference.get_value<std::string>();
        if (!identifier(name))
          throw std::runtime_error("Invalid advisor preference: " + name);
        rule.preferences.push_back(name);
        direction += (direction.empty() ? "" : "+") + name;
      }
      if (direction.empty())
        direction = "neutral";
      if (!identifier(rule.trait) || !identifier(rule.family) ||
          !traits.insert(rule.trait).second || !slots.contains(rule.slot) ||
          !services.contains(rule.service) || rule.direction != direction ||
          rule.tier < 0 || rule.tier > 3 || rule.amount < 0 ||
          rule.preferences.empty() != (rule.amount == 0))
        throw std::runtime_error("Invalid advisor rule: " + rule.trait);
      std::ifstream input(directory / (rule.trait + ".txt"), std::ios::binary);
      if (!input)
        throw std::runtime_error("Missing advisor AI resource: " + rule.trait);
      rule.script.assign(std::istreambuf_iterator<char>(input), {});
      if (rule.script.find("ai_will_do") == std::string::npos ||
          (rule.amount &&
           (rule.script.find("on_add") == std::string::npos ||
            rule.script.find("on_remove") == std::string::npos ||
            rule.script.find("RPX_ADVISOR_TOKEN") == std::string::npos)))
        throw std::runtime_error("Invalid advisor AI resource: " + rule.trait);
      result.push_back(std::move(rule));
    }
    if (result.empty())
      throw std::runtime_error("Empty military advisor catalogue");
    std::sort(result.begin(), result.end(),
              [](const auto &a, const auto &b) { return a.trait < b.trait; });
    return result;
  } catch (const std::exception &error) {
    throw std::runtime_error("Cannot load military advisor AI resources from " +
                             directory.string() + ": " + error.what());
  }
}

std::string militaryAdvisorSlot(Arda::Type type) {
  switch (type) {
  case Arda::Type::ArmyChief:
    return "army_chief";
  case Arda::Type::NavyChief:
    return "navy_chief";
  case Arda::Type::AirForceChief:
    return "air_chief";
  case Arda::Type::HighCommand:
    return "high_command";
  default:
    return {};
  }
}

std::map<std::string, std::vector<std::string>>
militaryAdvisorRoster(const MilitaryAdvisorRules &rules,
                      const std::string &countryTag, uint64_t seed) {
  std::mt19937_64 random(seed ^
                         hashText("rpx_military_advisors:" + countryTag));
  std::set<std::string> usedTraits, highFamilies, oldGuards;
  std::map<std::string, int> directionCounts, familyCounts;
  auto choose = [&](const std::string &slot, const std::string &service,
                    std::set<std::string> &batchDirections) {
    std::vector<const MilitaryAdvisorRule *> candidates;
    int minimumDirection = std::numeric_limits<int>::max();
    int minimumFamily = std::numeric_limits<int>::max();
    for (const auto &rule : rules) {
      if (rule.slot != slot || (!service.empty() && rule.service != service) ||
          usedTraits.contains(rule.trait) ||
          (slot == "high_command" && highFamilies.contains(rule.family)) ||
          (slot != "high_command" &&
           batchDirections.contains(rule.direction)) ||
          (rule.amount == 0 && oldGuards.contains(slot)))
        continue;
      const auto direction = directionCounts[slot + ":" + rule.direction];
      const auto family = familyCounts[rule.family];
      if (direction < minimumDirection ||
          (direction == minimumDirection && family < minimumFamily)) {
        minimumDirection = direction;
        minimumFamily = family;
        candidates.clear();
      }
      if (direction == minimumDirection && family == minimumFamily)
        candidates.push_back(&rule);
    }
    if (candidates.empty())
      throw std::runtime_error(
          "Insufficient contrasting military advisor candidates for " + slot);
    std::sort(candidates.begin(), candidates.end(),
              [](const auto *a, const auto *b) { return a->trait < b->trait; });
    const auto &selected = *candidates[std::uniform_int_distribution<size_t>(
        0, candidates.size() - 1)(random)];
    usedTraits.insert(selected.trait);
    ++directionCounts[slot + ":" + selected.direction];
    ++familyCounts[selected.family];
    batchDirections.insert(selected.direction);
    if (slot == "high_command")
      highFamilies.insert(selected.family);
    if (selected.amount == 0)
      oldGuards.insert(slot);
    return selected.trait;
  };
  std::map<std::string, std::vector<std::string>> result;
  for (int batch = 0; batch < 4; ++batch) {
    for (const auto &[slot, count] : std::map<std::string, int>{
             {"army_chief", 4}, {"navy_chief", 2}, {"air_chief", 2}}) {
      std::set<std::string> directions;
      for (int index = 0; index < count; ++index)
        result[slot].push_back(choose(slot, "", directions));
    }
    for (const auto *service : {"army", "navy", "air"}) {
      std::set<std::string> directions;
      for (int index = 0; index < 2; ++index)
        result["high_command"].push_back(
            choose("high_command", service, directions));
    }
  }
  return result;
}

std::string militaryAdvisorScript(const MilitaryAdvisorRule &rule,
                                  const std::string &advisorId) {
  const std::string placeholder = "RPX_ADVISOR_TOKEN";
  const auto token = "rpx_military_advisor_" +
                     std::to_string(hashText(advisorId + ":" + rule.slot));
  auto result = rule.script;
  for (size_t position = 0;
       (position = result.find(placeholder, position)) != std::string::npos;) {
    result.replace(position, placeholder.size(), token);
    position += token.size();
  }
  return result;
}
} // namespace Rpx::Hoi4
