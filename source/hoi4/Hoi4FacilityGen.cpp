#include "hoi4/Hoi4FacilityGen.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>

namespace Rpx::Hoi4 {
namespace {
struct Site {
  std::shared_ptr<Region> state;
  int ordinary = -1, naval = -1;
};

Site siteFor(const std::shared_ptr<Region> &state) {
  Site site{state};
  if (!state || !state->isLand() || state->stateCategory == 0)
    return site;
  std::set<int> land, coast;
  for (const auto &province : state->provinces) {
    if (!province || !province->isLand())
      continue;
    land.insert(province->ID);
    if (province->isCoastalToOcean() || !province->coastalPixels.empty() ||
        std::any_of(
            state->resolvedPorts.begin(), state->resolvedPorts.end(),
            [&](const auto &port) { return port.provinceID == province->ID; }))
      coast.insert(province->ID);
  }
  for (const auto &building : state->buildings) {
    if (building.name == "special_project_facility_spawn" &&
        land.contains(building.provinceID) &&
        (site.ordinary < 0 || building.provinceID < site.ordinary))
      site.ordinary = building.provinceID;
    if (building.name == "naval_base_spawn" &&
        coast.contains(building.provinceID)) {
      const bool port = state->navalBases.contains(building.provinceID);
      const bool previousPort = state->navalBases.contains(site.naval);
      if (site.naval < 0 || (port && !previousPort) ||
          (port == previousPort && building.provinceID < site.naval))
        site.naval = building.provinceID;
    }
  }
  return site;
}

int focusWeight(double focus) {
  return 10 + static_cast<int>(
                  std::isfinite(focus) ? std::clamp(focus, 0.0, 100.0) : 0);
}
} // namespace

FacilityScripts generateFacilityScripts(const Hoi4Data &data,
                                        bool includeStartingGrants) {
  FacilityScripts out;
  out.effects = "# Generated facility sites and AI-only starting allocations\n"
                "rpx_facility_initialize_scenario = {\n";
  std::map<int, Site> sites;
  for (const auto &state : data.hoi4States)
    if (state)
      sites.emplace(state->ID, siteFor(state));
  auto countries = data.hoi4Countries;
  std::erase(countries, nullptr);
  std::sort(countries.begin(), countries.end(),
            [](const auto &a, const auto &b) { return a->tag < b->tag; });
  for (const auto &country : countries)
    for (const auto &state : country->hoi4Regions)
      if (state)
        sites.emplace(state->ID, siteFor(state));
  for (const auto &[id, site] : sites) {
    if (site.ordinary < 0 && site.naval < 0)
      continue;
    out.effects += std::to_string(id + 1) + " = {\n";
    if (site.ordinary >= 0)
      out.effects += "set_variable = { rpx_facility_ordinary_province = " +
                     std::to_string(site.ordinary + 1) + " }\n";
    if (site.naval >= 0)
      out.effects += "set_variable = { rpx_facility_naval_province = " +
                     std::to_string(site.naval + 1) + " }\n";
    out.effects += "}\n";
  }
  constexpr std::array<const char *, 3> types{"land", "air", "naval"};
  if (!includeStartingGrants) {
    out.effects += "}\n";
    return out;
  }
  for (const auto &country : countries) {
    if (country->rank != Arda::Rank::GreatPower || country->tag.empty())
      continue;
    std::vector<Site> available;
    for (const auto &state : country->hoi4Regions)
      if (state && sites.contains(state->ID) &&
          (sites.at(state->ID).ordinary >= 0 || sites.at(state->ID).naval >= 0))
        available.push_back(sites.at(state->ID));
    std::sort(
        available.begin(), available.end(),
        [](const auto &a, const auto &b) { return a.state->ID < b.state->ID; });
    available.erase(std::unique(available.begin(), available.end(),
                                [](const auto &a, const auto &b) {
                                  return a.state->ID == b.state->ID;
                                }),
                    available.end());
    std::array<int, 3> weights{focusWeight(country->landFocus),
                               focusWeight(country->airFocus),
                               focusWeight(country->navalFocus)};
    const int count = RandNum::getRandom(1, 3);
    for (int grant = 0; grant < count && !available.empty(); ++grant) {
      auto eligible = weights;
      for (std::size_t type = 0; type < types.size(); ++type)
        if (std::none_of(available.begin(), available.end(),
                         [&](const auto &s) {
                           return (type == 2 ? s.naval : s.ordinary) >= 0;
                         }))
          eligible[type] = 0;
      int total = 0;
      for (int weight : eligible)
        total += weight;
      if (!total)
        break;
      int choice = RandNum::getRandom(1, total), type = 0;
      while (type + 1 < static_cast<int>(types.size()) &&
             (choice -= eligible[type]) > 0)
        ++type;
      weights[type] = 0;
      // Developed states and the capital are preferred, but selection is
      // random.
      std::vector<int> stateWeights;
      total = 0;
      for (const auto &s : available) {
        int weight = 0;
        if ((type == 2 ? s.naval : s.ordinary) >= 0)
          weight = 1 + std::clamp(s.state->infrastructure, 0, 5) +
                   std::max(0, s.state->civilianFactories) +
                   std::max(0, s.state->armsFactories) +
                   (s.state->ID == country->capitalRegionID ? 10 : 0);
        stateWeights.push_back(weight);
        total += weight;
      }
      choice = RandNum::getRandom(1, total);
      std::size_t selected = 0;
      while (selected + 1 < available.size() &&
             (choice -= stateWeights[selected]) > 0)
        ++selected;
      const auto &s = available[selected];
      out.grants.push_back({country->tag, types[type], s.state->ID + 1,
                            (type == 2 ? s.naval : s.ordinary) + 1});
      available.erase(available.begin() + selected);
    }
  }
  for (const auto &grant : out.grants) {
    const auto state = std::to_string(grant.state);
    const auto province = std::to_string(grant.province);
    out.effects +=
        grant.country +
        " = { if = { limit = { exists = yes is_ai = yes has_capitulated = no "
        "rpx_facility_missing_" +
        grant.type + " = yes " + state +
        " = { is_owned_by = PREV rpx_facility_site_valid = yes } }\n" + state +
        " = { add_building_construction = { type = " + grant.type +
        "_facility level = 1 province = " + province +
        " instant_build = yes } }\n"
        "add_to_variable = { rpx_facility_starting_count = 1 } } }\n";
  }
  out.effects += "}\n";
  return out;
}
} // namespace Rpx::Hoi4
