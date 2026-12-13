#include "hoi4/Hoi4NarrativeGen.h"
#include <algorithm>
#include <set>

namespace Rpx::Hoi4 {
namespace {
std::string quote(std::string text) {
  std::string result;
  for (char c : text) {
    if (c == '\r')
      continue;
    if (c == '\n') {
      result += "\\n";
      continue;
    }
    if (c == '"' || c == '\\')
      result += '\\';
    result += c;
  }
  return "\"" + result + "\"";
}
struct Place {
  int id;
  std::string name, owner;
  double importance;
  bool city, capital, major;
};
} // namespace
NarrativeScripts
generateNarrativeScripts(const Hoi4Data &data,
                         const CityReportCatalogue &catalogue) {
  NarrativeScripts out;
  out.localisation = "l_language:\n rpx_places_ok:0 \"Acknowledged\"\n";
  out.events = "add_namespace = rpx_places\n";
  out.effects = "rpx_story_record_tick = {\n";
  std::vector<Place> places;
  auto countries = data.hoi4Countries;
  std::sort(countries.begin(), countries.end(),
            [](const auto &a, const auto &b) { return a->tag < b->tag; });
  std::map<int, std::shared_ptr<Arda::ArdaProvince>> provinces;
  std::set<int> ports;
  auto indexState = [&](const auto &state) {
    for (const auto &province : state->ardaProvinces)
      if (province)
        provinces[province->ID] = province;
    for (const auto &[province, level] : state->navalBases)
      if (level > 0)
        ports.insert(province);
  };
  for (const auto &state : data.hoi4States)
    indexState(state);
  for (const auto &country : countries)
    for (const auto &state : country->hoi4Regions)
      indexState(state);
  for (const auto &country : countries) {
    if (country->ownedRegions.empty())
      continue;
    const auto &tag = country->tag;
    double total = 0;
    std::string controlled;
    std::vector<Place> cities, regions;
    auto states = country->hoi4Regions;
    std::sort(states.begin(), states.end(),
              [](const auto &a, const auto &b) { return a->ID < b->ID; });
    for (const auto &state : states) {
      regions.push_back(
          {state->ID + 1, state->name, tag,
           static_cast<double>(state->civilianFactories + state->armsFactories +
                               state->dockyards),
           false, false, false});
      for (const auto &[province, vp] : state->victoryPointsMap) {
        if (!vp || vp->amount <= 0)
          continue;
        total += vp->amount;
        controlled += "if = { limit = { controls_province = " +
                      std::to_string(province + 1) +
                      " } add_to_variable = { rpx_story_controlled_vp = " +
                      std::to_string(vp->amount) + " } }\n";
        if (vp->location || state->ID == country->capitalRegionID)
          cities.push_back(
              {province + 1,
               vp->location ? vp->location->name : country->name + " Capital",
               tag, static_cast<double>(vp->amount), true,
               state->ID == country->capitalRegionID,
               country->rank == Arda::Rank::GreatPower});
      }
    }
    out.effects += "if = { limit = { tag = " + tag +
                   " }\n set_variable = { rpx_story_controlled_vp = 0 }\n" +
                   controlled;
    if (total > 0)
      out.effects +=
          "set_variable = { rpx_story_vp_loss = rpx_story_controlled_vp }\n "
          "divide_variable = { rpx_story_vp_loss = " +
          std::to_string(total) +
          " }\n multiply_variable = { rpx_story_vp_loss = -1 }\n "
          "add_to_variable = { rpx_story_vp_loss = 1 }\n";
    out.effects += "}\n";
    // The civilisation capital can be a location that receives no HOI4 VP.
    // Keep an exact match when available; otherwise track the principal VP
    // city in the exported capital state instead of silently omitting it.
    std::sort(cities.begin(), cities.end(), [&](const auto &a, const auto &b) {
      const bool exactA = a.capital && a.id == country->capitalProvinceID + 1;
      const bool exactB = b.capital && b.id == country->capitalProvinceID + 1;
      if (exactA != exactB)
        return exactA;
      if (a.capital != b.capital)
        return a.capital;
      return a.importance != b.importance ? a.importance > b.importance
                                          : a.id < b.id;
    });
    bool capitalFound = false;
    for (auto &city : cities) {
      city.capital = city.capital && !capitalFound;
      capitalFound = capitalFound || city.capital;
    }
    if (!capitalFound) {
      int province = -1;
      for (const auto &state : states)
        if (state->ID == country->capitalRegionID)
          for (const auto &candidate : state->ardaProvinces)
            if (candidate &&
                (province < 0 || candidate->ID == country->capitalProvinceID ||
                 (province != country->capitalProvinceID &&
                  candidate->ID < province)))
              province = candidate->ID;
      if (province >= 0)
        cities.push_back({province + 1, country->name + " Capital", tag, 0,
                          true, true, false});
      else
        Fwg::Utils::Logging::logLine(
            "HOI4: Cannot generate capital report for ", tag,
            ": no valid capital province");
    }
    std::erase_if(cities, [](const auto &city) {
      return !city.capital && city.importance < 8;
    });
    places.insert(places.end(), cities.begin(), cities.end());
    std::sort(regions.begin(), regions.end(), [](const auto &a, const auto &b) {
      return a.importance != b.importance ? a.importance > b.importance
                                          : a.id < b.id;
    });
    if (regions.size() > 3)
      regions.resize(3);
    places.insert(places.end(), regions.begin(), regions.end());
  }
  out.effects += "}\n rpx_story_place_tick = {\n";
  int event = 1;
  for (const auto &place : places) {
    const auto stem = std::string("rpx_place_") +
                      (place.city ? "city_" : "state_") +
                      std::to_string(place.id);
    const auto control =
        std::string(place.city ? "controls_province = " : "controls_state = ") +
        std::to_string(place.id);
    const bool headline =
        place.city && (place.capital || place.importance >= 10);
    CityReportContext context{
        place.owner, place.name, place.id, place.capital, {}};
    if (place.city) {
      if (const auto found = provinces.find(place.id - 1);
          found != provinces.end()) {
        const auto &province = found->second;
        auto addTerrain = [&](const auto &p) {
          if (!p->isSea() && !p->isLake()) {
            context.geography.insert(p->terrainType);
            if (p->terrainType == "jungle")
              context.geography.insert("forest");
          }
        };
        addTerrain(province);
        for (const auto &neighbour : province->provinceNeighbours)
          if (neighbour)
            if (const auto nearby = provinces.find(neighbour->ID);
                nearby != provinces.end())
              addTerrain(nearby->second);
        if (!province->riverPixels.empty())
          context.geography.insert("river");
        if (ports.contains(province->ID))
          context.geography.insert("harbour");
      }
    }
    out.effects += "if = { limit = { tag = " + place.owner + " }\n";
    out.effects += "save_event_target_as = rpx_story_place_observer\n"
                   "if = { limit = { NOT = { has_variable = " +
                   stem + "_controller } } set_variable = { " + stem +
                   "_controller = THIS.id } }\n"
                   "set_temp_variable = { rpx_story_place_found = 0 }\n"
                   "random_country = { limit = { " +
                   control +
                   " } save_event_target_as = rpx_story_captor "
                   "event_target:rpx_story_place_observer = { "
                   "set_temp_variable = { rpx_story_place_found = 1 } } }\n"
                   "var:" +
                   stem +
                   "_controller = { save_event_target_as = rpx_story_loser }\n";
    for (int recapture = 0; recapture < 2; ++recapture) {
      const auto eid = "rpx_places." + std::to_string(event++);
      const auto flag = stem + (recapture ? "_recovered" : "_fell");
      const auto condition = recapture ? control : "NOT = { " + control + " }";
      out.effects +=
          "if = { limit = { check_variable = { rpx_story_place_found > 0 } "
          "NOT = { check_variable = { var = " +
          stem +
          "_controller value = event_target:rpx_story_captor.id compare = "
          "equals } } " +
          condition + " NOT = { has_country_flag = " + flag + " } ";
      if (recapture)
        out.effects += "has_country_flag = " + stem + "_fell ";
      if (!recapture)
        out.effects += "OR = { has_country_flag = rpx_story_capture_resolution "
                       "event_target:rpx_story_captor = { has_war_with = "
                       "event_target:rpx_story_loser } } ";
      out.effects += "}\n";
      out.effects += "set_country_flag = " + flag + "\n";
      out.effects += "save_event_target_as = rpx_story_original_owner\n";
      if (headline)
        // Address each player directly; these news events must not broadcast
        // again through major = yes or multiplayer recipients get duplicates.
        out.effects += "every_country = { limit = { is_ai = no } "
                       "news_event = { id = " +
                       eid + " } }\n";
      else {
        out.effects += "every_country = { limit = { is_ai = no OR = { tag = "
                       "event_target:rpx_story_loser "
                       "tag = event_target:rpx_story_captor has_war_with = "
                       "event_target:rpx_story_loser "
                       "has_war_with = event_target:rpx_story_captor ";
        out.effects += "} } country_event = { id = " + eid + " } }\n";
      }
      out.effects += "}\n";
      out.events += std::string(headline ? "news_event" : "country_event") +
                    " = { id = " + eid + " title = " + eid +
                    ".t desc = " + eid +
                    ".d picture = GFX_report_event_soldiers_marching "
                    "is_triggered_only = yes ";
      if (place.city) {
        const auto text = composeCityReport(catalogue, context, recapture != 0);
        out.events += "option = { name = " + eid +
                      ".owner trigger = { tag = "
                      "event_target:rpx_story_original_owner } } "
                      "option = { name = " +
                      eid +
                      ".captor trigger = { NOT = { tag = "
                      "event_target:rpx_story_original_owner } tag = "
                      "event_target:rpx_story_captor } } "
                      "option = { name = " +
                      eid +
                      ".observer trigger = { NOT = { tag = "
                      "event_target:rpx_story_original_owner } NOT = { tag = "
                      "event_target:rpx_story_captor } } } }\n";
        out.localisation += " " + eid + ".t:0 " + quote(text.title) + "\n " +
                            eid + ".d:0 " + quote(text.description) + "\n " +
                            eid + ".owner:0 " + quote(text.ownerOption) +
                            "\n " + eid + ".captor:0 " +
                            quote(text.captorOption) + "\n " + eid +
                            ".observer:0 " + quote(text.observerOption) + "\n";
        continue;
      }
      out.events += "option = { name = rpx_places_ok } }\n";
      out.localisation +=
          " " + eid + ".t:0 " +
          quote(place.name + (recapture ? " Recovered" : " Falls")) + "\n";
      out.localisation +=
          " " + eid + ".d:0 " +
          quote(recapture ? place.name + " has returned to the control of " +
                                "[" + place.owner + ".GetName]."
                          : place.name + " has fallen to "
                                         "[rpx_story_captor.GetName].") +
          "\n";
    }
    out.effects += "if = { limit = { check_variable = { rpx_story_place_found "
                   "> 0 } } set_variable = { " +
                   stem +
                   "_controller = event_target:rpx_story_captor.id } }\n";
    out.effects += "if = { limit = { has_war = no NOT = { has_country_flag = "
                   "rpx_story_capture_resolution } } clr_country_flag = " +
                   stem + "_fell clr_country_flag = " + stem +
                   "_recovered }\n}\n";
  }
  out.effects += "}\n";
  out.hooks = "on_actions = { on_daily = { effect = { rpx_story_record_tick = "
              "yes rpx_story_place_tick = yes } } "
              "on_state_control_changed = { effect = { every_country = { "
              "rpx_story_place_tick = yes } } } "
              "on_capitulation_immediate = { effect = { rpx_story_place_tick = "
              "yes } } on_annex = { effect = { FROM = { if = { limit = { "
              "has_capitulated = yes } set_country_flag = "
              "rpx_story_capture_resolution rpx_story_place_tick = yes "
              "clr_country_flag = rpx_story_capture_resolution } } } } }\n";
  return out;
}
} // namespace Rpx::Hoi4
