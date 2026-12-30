#include "UI/Hoi4UI.h"
#include "misc/cpp/imgui_stdlib.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <map>
#include <numeric>

namespace Rpx::UI::Hoi4 {
namespace {

template <typename Type>
void showCountSection(const char *title, const std::map<Type, int> &counts,
                      const std::map<Type, std::string> &labels) {
  if (!ImGui::TreeNode(title))
    return;
  for (const auto &[type, count] : counts) {
    const auto label = labels.find(type);
    if (label != labels.end() && count > 0)
      ImGui::Text("%s: %d", label->second.c_str(), count);
  }
  ImGui::TreePop();
}

const std::map<Rpx::Hoi4::CombatRegimentType, std::string> combatRegimentLabels{
    {Rpx::Hoi4::CombatRegimentType::Irregulars, "Irregulars"},
    {Rpx::Hoi4::CombatRegimentType::Infantry, "Infantry"},
    {Rpx::Hoi4::CombatRegimentType::Cavalry, "Cavalry"},
    {Rpx::Hoi4::CombatRegimentType::Motorized, "Motorized"},
    {Rpx::Hoi4::CombatRegimentType::LightArmor, "Light armor"},
    {Rpx::Hoi4::CombatRegimentType::AntiTank, "Anti-tank"},
    {Rpx::Hoi4::CombatRegimentType::AntiAir, "Anti-air"},
    {Rpx::Hoi4::CombatRegimentType::Artillery, "Artillery"},
    {Rpx::Hoi4::CombatRegimentType::MotorizedAntiTank, "Motorized anti-tank"},
    {Rpx::Hoi4::CombatRegimentType::MotorizedAntiAir, "Motorized anti-air"},
    {Rpx::Hoi4::CombatRegimentType::MotorizedArtillery, "Motorized artillery"},
    {Rpx::Hoi4::CombatRegimentType::Paratroopers, "Paratroopers"},
    {Rpx::Hoi4::CombatRegimentType::Marines, "Marines"},
    {Rpx::Hoi4::CombatRegimentType::Mountaineers, "Mountaineers"}};

const std::map<Rpx::Hoi4::SupportRegimentType, std::string>
    supportRegimentLabels{
        {Rpx::Hoi4::SupportRegimentType::Engineer, "Engineers"},
        {Rpx::Hoi4::SupportRegimentType::Recon, "Recon"},
        {Rpx::Hoi4::SupportRegimentType::FieldHospital, "Field hospitals"},
        {Rpx::Hoi4::SupportRegimentType::Logistics, "Logistics"},
        {Rpx::Hoi4::SupportRegimentType::Maintenance, "Maintenance"},
        {Rpx::Hoi4::SupportRegimentType::AntiTank, "Anti-tank"},
        {Rpx::Hoi4::SupportRegimentType::AntiAir, "Anti-air"},
        {Rpx::Hoi4::SupportRegimentType::Artillery, "Artillery"}};

const std::map<Rpx::Hoi4::PlaneRole, std::string> planeRoleLabels{
    {Rpx::Hoi4::PlaneRole::Fighter, "Fighters"},
    {Rpx::Hoi4::PlaneRole::Cas, "Close air support"},
    {Rpx::Hoi4::PlaneRole::NavalBomber, "Naval bombers"},
    {Rpx::Hoi4::PlaneRole::TacticalBomber, "Tactical bombers"},
    {Rpx::Hoi4::PlaneRole::StrategicBomber, "Strategic bombers"},
    {Rpx::Hoi4::PlaneRole::CarrierCas, "Carrier close air support"},
    {Rpx::Hoi4::PlaneRole::CarrierFighter, "Carrier fighters"},
    {Rpx::Hoi4::PlaneRole::CarrierNavalBomber, "Carrier naval bombers"}};

std::map<Rpx::Hoi4::CombatRegimentType, int>
countCombatRegiments(const Rpx::Hoi4::Hoi4Country &country) {
  std::map<Rpx::Hoi4::CombatRegimentType, int> counts;
  for (const auto &division : country.divisions) {
    for (const auto &column : division.divisionTemplate.regiments) {
      for (const auto regiment : column)
        ++counts[regiment];
    }
  }
  return counts;
}

std::map<Rpx::Hoi4::SupportRegimentType, int>
countSupportRegiments(const Rpx::Hoi4::Hoi4Country &country) {
  std::map<Rpx::Hoi4::SupportRegimentType, int> counts;
  for (const auto &division : country.divisions) {
    for (const auto regiment : division.divisionTemplate.supportRegiments)
      ++counts[regiment];
  }
  return counts;
}

std::map<Rpx::Hoi4::PlaneRole, int>
countAirWings(const Rpx::Hoi4::Hoi4Country &country) {
  std::map<Rpx::Hoi4::PlaneRole, int> counts;
  for (const auto &wing : country.airWings)
    counts[wing.role] += wing.amount;
  return counts;
}

std::map<Rpx::Hoi4::ShipClassType, int>
countShips(const Rpx::Hoi4::Hoi4Country &country) {
  std::map<Rpx::Hoi4::ShipClassType, int> counts;
  for (const auto &ship : country.ships) {
    if (ship)
      ++counts[ship->shipClass.type];
  }
  return counts;
}

void showForceSummary(const Rpx::Hoi4::Hoi4Country &country) {
  ImGui::SeparatorText("Generated Forces");
  ImGui::Text("Divisions: %zu", country.divisions.size());
  ImGui::Text("Army brigades");
  showCountSection("Combat brigades", countCombatRegiments(country),
                   combatRegimentLabels);
  showCountSection("Support brigades", countSupportRegiments(country),
                   supportRegimentLabels);
  showCountSection("Air force by type", countAirWings(country),
                   planeRoleLabels);
  showCountSection("Navy by class", countShips(country),
                   Rpx::Hoi4::shipClassTypeMap);
}

} // namespace

int showHoi4Configure(std::shared_ptr<Hoi4Gen> generator) {
  const auto previousResources = generator->modConfig.resources;
  const auto previousResourceFactor = generator->ardaConfig.resourceFactor;
  const std::array previousMilitary = {
      generator->modConfig.startingArmyStrengthFactor,
      generator->modConfig.startingNavyStrengthFactor,
      generator->modConfig.startingAirforceStrengthFactor};

  ImGui::SeparatorText("Military Starting Forces");
  ImGui::TextWrapped(
      "Configure the initial strength of armed forces for all countries.");

  {
    Fwg::UI::Elements::GridLayout grid(3, 220.0f, 12.0f);

    grid.AddInputFloat("Starting Army Factor",
                       &generator->modConfig.startingArmyStrengthFactor, 0.0f,
                       10.0f);
    grid.AddInputFloat("Starting Navy Factor",
                       &generator->modConfig.startingNavyStrengthFactor, 0.0f,
                       10.0f);
    grid.AddInputFloat("Starting Airforce Factor",
                       &generator->modConfig.startingAirforceStrengthFactor,
                       0.0f, 10.0f);
  }

  ImGui::Spacing();
  ImGui::SeparatorText("Resource Configuration");
  ImGui::TextWrapped(
      "Adjust resource prevalence and distribution across the world.");

  {
    Fwg::UI::Elements::GridLayout grid(3, 180.0f, 12.0f);

    grid.AddInputFloat("Overall Factor", &generator->ardaConfig.resourceFactor,
                       0.0f, 10.0f);
    grid.NextRow();

    grid.AddInputDouble("Aluminium",
                        &generator->modConfig.resources["aluminium"][0], 0.0,
                        10.0);
    grid.AddInputDouble("Coal", &generator->modConfig.resources["coal"][0], 0.0,
                        10.0);
    grid.AddInputDouble(
        "Chromium", &generator->modConfig.resources["chromium"][0], 0.0, 10.0);
    grid.AddInputDouble("Oil", &generator->modConfig.resources["oil"][0], 0.0,
                        10.0);
    grid.AddInputDouble("Rubber", &generator->modConfig.resources["rubber"][0],
                        0.0, 10.0);
    grid.AddInputDouble("Steel", &generator->modConfig.resources["steel"][0],
                        0.0, 10.0);
    grid.AddInputDouble(
        "Tungsten", &generator->modConfig.resources["tungsten"][0], 0.0, 10.0);
  }

  ImGui::Spacing();
  ImGui::SeparatorText("Weather Configuration");
  ImGui::TextWrapped("Configure base chances for various weather conditions in "
                     "strategic regions.");

  {
    Fwg::UI::Elements::GridLayout grid(3, 180.0f, 12.0f);

    grid.AddInputDouble(
        "Light Rain",
        &generator->modConfig.weatherChances["baseLightRainChance"], 0.0, 1.0);
    grid.AddInputDouble(
        "Heavy Rain",
        &generator->modConfig.weatherChances["baseHeavyRainChance"], 0.0, 1.0);
    grid.AddInputDouble(
        "Mud", &generator->modConfig.weatherChances["baseMudChance"], 0.0, 1.0);
    grid.AddInputDouble(
        "Blizzard", &generator->modConfig.weatherChances["baseBlizzardChance"],
        0.0, 1.0);
    grid.AddInputDouble(
        "Sandstorm",
        &generator->modConfig.weatherChances["baseSandstormChance"], 0.0, 1.0);
    grid.AddInputDouble("Snow",
                        &generator->modConfig.weatherChances["baseSnowChance"],
                        0.0, 1.0);
  }

  ImGui::Spacing();

  if (previousResources != generator->modConfig.resources ||
      previousResourceFactor != generator->ardaConfig.resourceFactor)
    generator->onResourceConfigurationChanged();
  unsigned branches = 0;
  if (previousMilitary[0] != generator->modConfig.startingArmyStrengthFactor)
    branches |= Rpx::Hoi4::UpdateArmy;
  if (previousMilitary[1] != generator->modConfig.startingNavyStrengthFactor)
    branches |= Rpx::Hoi4::UpdateNavy;
  if (previousMilitary[2] !=
      generator->modConfig.startingAirforceStrengthFactor)
    branches |= Rpx::Hoi4::UpdateAir;
  generator->onMilitaryConfigurationChanged(branches);
  return 0;
}

unsigned MapEditorModule::showCountryEditor(
    const std::shared_ptr<Arda::Country> &country,
    Fwg::UI::Elements::GridLayout &grid) const {
  const auto hoi4Country =
      std::dynamic_pointer_cast<Rpx::Hoi4::Hoi4Country>(country);
  if (!hoi4Country) {
    return false;
  }

  bool identityChanged = grid.AddInputText("Full Name", &hoi4Country->fullName);
  const std::array<const char *, 7> gfxCultureTypes{
      "asian",         "african",          "middle_eastern",
      "southamerican", "western_european", "eastern_european",
      "commonwealth"};
  const char *gfxCultureNames[] = {
      "Asian",          "African",          "Middle Eastern",
      "South American", "Western European", "Eastern European",
      "Commonwealth"};
  const auto currentCulture = std::find(
      gfxCultureTypes.begin(), gfxCultureTypes.end(), hoi4Country->gfxCulture);
  int gfxCulture =
      currentCulture == gfxCultureTypes.end()
          ? -1
          : static_cast<int>(currentCulture - gfxCultureTypes.begin());
  if (grid.AddCombo("GFX Culture", &gfxCulture, gfxCultureNames,
                    IM_ARRAYSIZE(gfxCultureNames))) {
    hoi4Country->gfxCulture = gfxCultureTypes[gfxCulture];
    identityChanged = true;
  }
  return identityChanged ? IdentityChanged : NoChange;
}

void showMilitaryCountrySummary(const Rpx::Hoi4::Hoi4Country &country) {
  showForceSummary(country);
}

bool showPoliticsEditor(
    const std::shared_ptr<Rpx::Hoi4::Hoi4Country> &hoi4Country) {
  bool changed = false;
  static Rpx::Hoi4::Hoi4Country draft;
  static int ideology = 0;
  static std::weak_ptr<Rpx::Hoi4::Hoi4Country> edited;
  if (edited.lock() != hoi4Country) {
    edited = hoi4Country;
    ideology = static_cast<int>(hoi4Country->ideology);
    draft.parties = hoi4Country->parties;
    draft.allowElections = hoi4Country->allowElections;
    draft.lastElection = hoi4Country->lastElection;
    draft.stability = hoi4Country->stability;
    draft.warSupport = hoi4Country->warSupport;
    draft.conscriptionLaw = hoi4Country->conscriptionLaw;
    draft.economyLaw = hoi4Country->economyLaw;
    draft.tradeLaw = hoi4Country->tradeLaw;
  }
  {
    {
      Fwg::UI::Elements::GridLayout fields(2, 220.0f, 12.0f);
      const char *ideologyNames[] = {"None", "Fascism", "Democratic",
                                     "Communism", "Neutrality"};
      fields.AddCombo("Ruling party", &ideology, ideologyNames,
                      IM_ARRAYSIZE(ideologyNames));
      const char *partyNames[] = {"Fascist popularity", "Democratic popularity",
                                  "Communist popularity", "Neutral popularity"};
      for (std::size_t i = 0; i < draft.parties.size(); ++i)
        fields.AddInputInt(partyNames[i], &draft.parties[i], 0, 100);
      fields.AddCheckbox("Allow elections", &draft.allowElections);
      fields.AddInputText("Last election", &draft.lastElection);
      fields.AddInputInt("Stability", &draft.stability, 0, 100);
      fields.AddInputInt("War support", &draft.warSupport, 0, 100);
      fields.AddInputText("Conscription law", &draft.conscriptionLaw);
      fields.AddInputText("Economy law", &draft.economyLaw);
      fields.AddInputText("Trade law", &draft.tradeLaw);
    }
    if (ImGui::Button("Normalise party popularity"))
      draft.normalisePartyPopularities();
    const auto total =
        std::accumulate(draft.parties.begin(), draft.parties.end(), 0);
    ImGui::Text("Total popularity: %d%%", total);
    ImGui::BeginDisabled(total != 100 ||
                         std::ranges::any_of(draft.parties, [](int value) {
                           return value < 0 || value > 100;
                         }));
    if (ImGui::Button("Apply")) {
      const auto rulingParty = static_cast<Arda::Utils::Ideology>(ideology);
      if (hoi4Country->ideology != rulingParty) {
        hoi4Country->ideology = rulingParty;
        hoi4Country->flag = Arda::Gfx::Flag(82, 52, rulingParty);
      }
      hoi4Country->parties = draft.parties;
      hoi4Country->allowElections = draft.allowElections;
      hoi4Country->lastElection = draft.lastElection;
      hoi4Country->stability = draft.stability;
      hoi4Country->warSupport = draft.warSupport;
      hoi4Country->conscriptionLaw = draft.conscriptionLaw;
      hoi4Country->economyLaw = draft.economyLaw;
      hoi4Country->tradeLaw = draft.tradeLaw;
      changed = true;
      edited.reset();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
      ImGui::CloseCurrentPopup();
  }
  return changed;
}

void MapEditorModule::showCountryAggregates(
    const std::shared_ptr<Arda::Country> &country,
    Fwg::UI::Elements::GridLayout &grid) const {
  const auto hoi4Country =
      std::dynamic_pointer_cast<Rpx::Hoi4::Hoi4Country>(country);
  if (!hoi4Country) {
    return;
  }

  int armsFactories = 0;
  int civilianFactories = 0;
  int dockyards = 0;
  double population = 0.0;
  std::map<std::string, double> resources;
  for (const auto &state : hoi4Country->hoi4Regions) {
    if (!state) {
      continue;
    }
    armsFactories += state->armsFactories;
    civilianFactories += state->civilianFactories;
    dockyards += state->dockyards;
    population += state->totalPopulation;
    for (const auto &[name, resource] : state->resources) {
      resources[name] += resource.amount;
    }
  }

  grid.AddText("States", "%zu", hoi4Country->hoi4Regions.size());
  grid.AddText("Population", "%.0f", population);
  grid.AddText("Arms Factories", "%d", armsFactories);
  grid.AddText("Civilian Factories", "%d", civilianFactories);
  grid.AddText("Dockyards", "%d", dockyards);
  grid.AddText("Research Slots", "%d", hoi4Country->researchSlots);

  if (!resources.empty()) {
    for (const auto &[name, amount] : resources) {
      grid.AddText(name.c_str(), "%.0f", amount);
    }
  }
}

void MapEditorModule::showContinentAggregates(
    const std::shared_ptr<Arda::ArdaContinent> &continent,
    Fwg::UI::Elements::GridLayout &grid) const {
  if (!continent) {
    return;
  }

  int armsFactories = 0;
  int civilianFactories = 0;
  int dockyards = 0;
  for (const auto &state : continent->ardaRegions) {
    const auto hoi4State = std::dynamic_pointer_cast<Rpx::Hoi4::Region>(state);
    if (!hoi4State) {
      continue;
    }
    armsFactories += hoi4State->armsFactories;
    civilianFactories += hoi4State->civilianFactories;
    dockyards += hoi4State->dockyards;
  }

  grid.AddText("HOI4 Continent Aggregates", "%s", "");
  grid.AddText("Arms Factories", "%d", armsFactories);
  grid.AddText("Civilian Factories", "%d", civilianFactories);
  grid.AddText("Dockyards", "%d", dockyards);
}

unsigned
MapEditorModule::showStateEditor(const std::shared_ptr<Arda::ArdaRegion> &state,
                                 Fwg::UI::Elements::GridLayout &grid) const {
  const auto hoi4State = std::dynamic_pointer_cast<Rpx::Hoi4::Region>(state);
  if (!hoi4State) {
    return false;
  }
  ImGui::SeparatorText("State Details");
  const bool arms =
      grid.AddInputInt("Arms Factories", &hoi4State->armsFactories, 0, 1000000);
  const bool civ = grid.AddInputInt("Civilian Factories",
                                    &hoi4State->civilianFactories, 0, 1000000);
  const bool docks =
      grid.AddInputInt("Dockyards", &hoi4State->dockyards, 0, 1000000);
  const bool infrastructure =
      grid.AddInputInt("Infrastructure", &hoi4State->infrastructure, 0, 5);
  const bool category =
      grid.AddInputInt("State Category", &hoi4State->stateCategory, 0, 9);
  hoi4State->authoredFactories |=
      (arms ? 1u : 0u) | (civ ? 2u : 0u) | (docks ? 4u : 0u);
  hoi4State->authoredInfrastructure |=
      (category ? 1u : 0u) | (infrastructure ? 2u : 0u);
  const bool changed = arms || civ || docks || infrastructure || category;
  unsigned changes = changed ? EconomyChanged : NoChange;
  if (arms)
    changes |= ArmsFactoriesChanged;
  if (civ)
    changes |= CivilianFactoriesChanged;
  if (docks)
    changes |= DockyardsChanged;
  if (!hoi4State->resources.empty()) {
    ImGui::SeparatorText("State Resources");
    for (auto &[name, resource] : hoi4State->resources) {
      if (grid.AddInputDouble(name.c_str(), &resource.amount, 0.0, 1000000000.0,
                              1, 10.0)) {
        changes |= ResourcesChanged;
        hoi4State->authoredResources = true;
      }
    }
  }
  return changes;
}

} // namespace Rpx::UI::Hoi4
