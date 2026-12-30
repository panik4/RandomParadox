#include "hoi4/Hoi4NavalOperations.h"
#include <map>
#include <set>
#include <sstream>

namespace Rpx::Hoi4 {
namespace {
struct Approach {
  std::set<int> states, ports, neighbours;
};
std::string check(const std::string &variable, int value,
                  const std::string &compare = "equals") {
  return "check_variable = { var = " + variable +
         " value = " + std::to_string(value) + " compare = " + compare + " } ";
}
std::string stateGate(const Approach &a, const std::string &gate) {
  std::string text = "OR = { ";
  for (int id : a.states)
    text += std::to_string(id) + " = { " + gate + " } ";
  return text + "} ";
}
void jsonArray(std::ostringstream &out, const std::set<int> &ids) {
  out << '[';
  bool first = true;
  for (int id : ids) {
    if (!first)
      out << ',';
    out << id;
    first = false;
  }
  out << ']';
}
} // namespace

NavalOperationsScripts generateNavalOperationsScripts(
    const Hoi4Data &data,
    const std::vector<std::shared_ptr<Arda::SuperRegion>> &regions) {
  NavalOperationsScripts out;
  std::map<int, int> provinceRegion;
  std::map<int, Approach> approaches;
  for (const auto &region : regions) {
    if (!region || !region->isSea())
      continue;
    approaches[region->ID + 1];
    for (const auto &area : region->ardaRegions)
      if (area)
        for (const auto &p : area->provinces)
          if (p && p->isSea())
            provinceRegion[p->ID] = region->ID + 1;
  }
  for (const auto &region : regions) {
    if (!region || !region->isSea())
      continue;
    for (const auto &area : region->ardaRegions)
      if (area)
        for (const auto &p : area->provinces)
          if (p)
            for (const auto &n : p->provinceNeighbours)
              if (n && provinceRegion.contains(n->ID) &&
                  provinceRegion.at(n->ID) != region->ID + 1)
                approaches[region->ID + 1].neighbours.insert(
                    provinceRegion.at(n->ID));
  }
  for (const auto &state : data.hoi4States) {
    if (!state || !state->isLand())
      continue;
    for (const auto &p : state->provinces) {
      if (!p || !p->isLand())
        continue;
      for (const auto &n : p->provinceNeighbours) {
        if (!n || !provinceRegion.contains(n->ID))
          continue;
        auto &a = approaches[provinceRegion.at(n->ID)];
        a.states.insert(state->ID + 1);
        if (state->navalBases.contains(p->ID))
          a.ports.insert(p->ID + 1);
      }
    }
  }
  std::ostringstream metadata;
  metadata << "{\"sea_regions\":[";
  bool first = true;
  for (const auto &[id, a] : approaches) {
    if (!first)
      metadata << ',';
    first = false;
    metadata << "{\"id\":" << id << ",\"adjacent_seas\":";
    jsonArray(metadata, a.neighbours);
    metadata << ",\"coastal_states\":";
    jsonArray(metadata, a.states);
    metadata << ",\"port_provinces\":";
    jsonArray(metadata, a.ports);
    metadata << '}';
  }
  metadata << "]}\n";
  out.metadata = metadata.str();

  const std::string slot = "rpx_ai_target_naval_region_";
  std::string reset, assess, choose, strategies;
  for (int i = 1; i <= 3; ++i)
    reset += "set_variable = { " + slot + std::to_string(i) + " = 0 }\n";
  for (const auto &[id, a] : approaches) {
    if (a.states.empty())
      continue;
    const auto suffix = std::to_string(id);
    const auto score = "rpx_naval_region_score_" + suffix;
    assess += "set_temp_variable = { " + score + " = 0 }\n";
    const auto home =
        stateGate(a, "is_owned_by = ROOT is_controlled_by = ROOT");
    const auto enemy = stateGate(a, "controller = { has_war_with = ROOT }");
    assess += "if = { limit = { " + home + " } add_to_temp_variable = { " +
              score + " = 10 } }\n";
    assess +=
        "if = { limit = { " +
        stateGate(a,
                  "is_owned_by = ROOT is_controlled_by = ROOT "
                  "any_province_building_level = { province = { "
                  "all_provinces = yes } building = naval_base level > 0 }") +
        " } add_to_temp_variable = { " + score + " = 5 } }\n";
    assess += "if = { limit = { " + enemy + " } add_to_temp_variable = { " +
              score + " = 15 }\n";
    std::string plans = "OR = { ";
    for (int state : a.states)
      plans += "has_naval_invasion_against_state = { state = " +
               std::to_string(state) + " preparation > 0 activated = no } ";
    plans += "} ";
    assess += "if = { limit = { " + plans + " } add_to_temp_variable = { " +
              score + " = 40 } } }\n";
    assess += "if = { limit = { " + home +
              " has_enemy_naval_control = " + suffix +
              " } add_to_temp_variable = { " + score + " = 20 } }\n";
    // One literal-ID strategy per coastal region; never country/opponent pairs.
    std::string selected = "OR = { ";
    for (int i = 1; i <= 3; ++i)
      selected += check(slot + std::to_string(i), id);
    selected += "} ";
    strategies +=
        "rpx_naval_approach_" + suffix +
        " = { enable = { is_ai = yes has_war = yes has_navy_size > 0 " +
        selected + " OR = { " + home + enemy +
        " } } abort_when_not_enabled = yes ai_strategy = { type = "
        "naval_dominance id = " +
        suffix + " value = 30 } }\n";
  }
  for (int i = 1; i <= 3; ++i) {
    choose += "set_temp_variable = { rpx_naval_best_score = 0 }\n";
    for (const auto &[id, a] : approaches) {
      if (a.states.empty())
        continue;
      const auto score = "rpx_naval_region_score_" + std::to_string(id);
      choose += "if = { limit = { check_variable = { var = " + score +
                " value = var:rpx_naval_best_score compare = greater_than } ";
      for (int previous = 1; previous < i; ++previous)
        choose +=
            "NOT = { " + check(slot + std::to_string(previous), id) + "} ";
      choose += "} set_temp_variable = { rpx_naval_best_score = " + score +
                " } set_variable = { " + slot + std::to_string(i) + " = " +
                std::to_string(id) + " } }\n";
    }
  }
  out.effects =
      "# Physical approaches, not a strait-access or invasion-route model.\n"
      "rpx_refresh_naval_regions = {\n"
      "if = { limit = { is_ai = yes has_war = yes has_navy_size > 0 }\n"
      "if = { limit = { NOT = { has_country_flag = rpx_naval_regions_hold } "
      "}\n" +
      reset + assess + choose +
      "set_country_flag = { flag = rpx_naval_regions_hold value = 1 days = 14 "
      "} "
      "} } else = { " +
      reset + "clr_country_flag = rpx_naval_regions_hold } }\n";
  out.strategies = strategies;
  return out;
}
} // namespace Rpx::Hoi4
