#include "UI/GUI.h"
#include "UI/Hoi4UI.h"
#include "UI/RpxPrerequisiteChecker.h"
#include "misc/cpp/imgui_stdlib.h"
#include <algorithm>

void GUI::processMapEditorSelection() {
  const auto selection = consumeMapSelection();
  if (!selection)
    return;

  const auto &click = selection->click;
  const auto &province = selection->province;
  switch (mapEditorState.activeLayer) {
  case Rpx::UI::MapEditorLayer::Countries:
  case Rpx::UI::MapEditorLayer::States:
    if (const auto &state = selection->region) {
      mapEditorState.selectedStateID = state->ID;
      if (!mapEditorState.drawBorders && state->owner)
        mapEditorState.selectedCountryTag = state->owner->tag;
    }
    break;
  case Rpx::UI::MapEditorLayer::Provinces:
    mapEditorState.selectedProvinceID = province->ID;
    break;
  case Rpx::UI::MapEditorLayer::Continents:
    if (province->continent) {
      mapEditorState.selectedContinentID = -1;
      for (const auto &continent :
           activeGenerator->ardaData.areaData.continents) {
        if (continent && continent->ID == province->continent->ID) {
          mapEditorState.selectedContinentID = continent->ID;
          break;
        }
      }
    } else {
      mapEditorState.selectedContinentID = -1;
    }
    break;
  case Rpx::UI::MapEditorLayer::Locations:
    mapEditorState.selectedLocationID = -1;
    for (const auto &region : activeGenerator->areaData.regions) {
      if (!region) {
        continue;
      }
      const auto location = std::ranges::find_if(
          region->locations, [pixel = click.pixel](const auto &candidate) {
            return candidate && std::ranges::find(candidate->pixels, pixel) !=
                                    candidate->pixels.end();
          });
      if (location != region->locations.end()) {
        mapEditorState.selectedLocationID = (*location)->ID;
        break;
      }
    }
    break;
  case Rpx::UI::MapEditorLayer::StrategicRegions:
    break;
  }
}

std::shared_ptr<Arda::ArdaRegion> GUI::getSelectedMapEditorState() const {
  const auto state = std::ranges::find_if(
      activeGenerator->ardaData.areaData.regions,
      [this](const auto &candidate) {
        return candidate && candidate->ID == mapEditorState.selectedStateID;
      });
  return state == activeGenerator->ardaData.areaData.regions.end() ? nullptr
                                                                   : *state;
}

std::shared_ptr<Arda::ArdaProvince> GUI::getSelectedMapEditorProvince() const {
  const auto province = std::ranges::find_if(
      activeGenerator->ardaData.areaData.provinces,
      [this](const auto &candidate) {
        return candidate && candidate->ID == mapEditorState.selectedProvinceID;
      });
  return province == activeGenerator->ardaData.areaData.provinces.end()
             ? nullptr
             : *province;
}

std::shared_ptr<Fwg::Civilization::Location>
GUI::getSelectedMapEditorLocation() const {
  for (const auto &region : activeGenerator->areaData.regions) {
    if (!region) {
      continue;
    }
    const auto location =
        std::ranges::find_if(region->locations, [this](const auto &candidate) {
          return candidate &&
                 candidate->ID == mapEditorState.selectedLocationID;
        });
    if (location != region->locations.end()) {
      return *location;
    }
  }
  return nullptr;
}

std::shared_ptr<Arda::ArdaContinent>
GUI::getSelectedMapEditorContinent() const {
  const auto continent = std::ranges::find_if(
      activeGenerator->ardaData.areaData.continents,
      [this](const auto &candidate) {
        return candidate && candidate->ID == mapEditorState.selectedContinentID;
      });
  return continent == activeGenerator->ardaData.areaData.continents.end()
             ? nullptr
             : *continent;
}

std::shared_ptr<Arda::Country> GUI::getSelectedMapEditorCountry(
    const std::shared_ptr<Arda::ArdaRegion> &state) const {
  if (!mapEditorState.selectedCountryTag.empty()) {
    const auto country = activeGenerator->ardaData.countries.find(
        mapEditorState.selectedCountryTag);
    if (country != activeGenerator->ardaData.countries.end()) {
      return country->second;
    }
  }
  return state ? state->owner : nullptr;
}

const Rpx::UI::MapEditorModule *GUI::getMapEditorModule() {
  if (activeGenerator->gameType == GameType::Hoi4) {
    static const Rpx::UI::Hoi4::MapEditorModule hoi4Module;
    return &hoi4Module;
  }
  return nullptr;
}

void GUI::showGenericCountryEditor(
    const std::shared_ptr<Arda::Country> &country) {
  std::string updatedTag = country->tag;
  static std::string bufferedTag;

  ImGui::SetNextItemOpen(true, ImGuiCond_FirstUseEver);
  if (!ImGui::CollapsingHeader("Country Editing")) {
    return;
  }

  ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(50, 80, 120, 100));
  ImGui::BeginChild("CountryEdit", ImVec2(0, 500), true, ImGuiWindowFlags_None);
  ImGui::SeparatorText("Country Details");

  Fwg::UI::Elements::GridLayout grid(2, scaled(180.0f), scaled(12.0f),
                                     scaled(180.0f));
  if (const auto *module = getMapEditorModule()) {
    module->showCountryAggregates(country, grid);
  }

  if (grid.AddInputText("Country Tag", &updatedTag)) {
    bufferedTag = updatedTag;
  }

  if (Fwg::UI::Elements::Button("Update Tag", false, ImVec2(120, 0))) {
    if (bufferedTag.size() != 3) {
      Fwg::Utils::Logging::logLine("Tag must be 3 characters long");
    } else if (activeGenerator->ardaData.countries.contains(bufferedTag) &&
               country->tag != bufferedTag) {
      Fwg::Utils::Logging::logLine("Country tag already exists");
    } else if (country->tag == bufferedTag) {
      Fwg::Utils::Logging::logLine("Tag is the same as the old one");
    } else {
      const auto oldTag = country->tag;
      activeGenerator->ardaData.countries.erase(oldTag);
      country->tag = bufferedTag;
      if (auto generator =
              std::dynamic_pointer_cast<Hoi4Gen>(activeGenerator)) {
        for (auto &faction : generator->modData.factions) {
          if (faction->factionLeader == oldTag)
            faction->factionLeader = bufferedTag;
          for (auto &tag : faction->memberTags)
            if (tag == oldTag)
              tag = bufferedTag;
        }
      }
      activeGenerator->ardaData.countries.insert({country->tag, country});
      if (auto generator =
              std::dynamic_pointer_cast<Hoi4Gen>(activeGenerator)) {
        generator->onCountryTerritoryEdited();
      }
      mapEditorState.selectedCountryTag = country->tag;
      mapEditorState.borderPaintCountryTag = country->tag;
      for (auto &region : country->ownedRegions) {
        region->owner = country;
        for (auto &province : region->ardaProvinces)
          province->owner = country->tag;
      }
    }
    if (activeGenerator->hasWorldImageData(Fwg::Cfg::Values()))
      activeGenerator->visualiseCountries(activeGenerator->countryMap,
                                          activeGenerator->worldMap);
    refreshMapEditorVisualization();
  }

  const bool nameChanged = grid.AddInputText("Country Name", &country->name);
  const bool adjectiveChanged =
      grid.AddInputText("Adjective", &country->adjective);
  if (nameChanged || adjectiveChanged)
    if (auto generator = std::dynamic_pointer_cast<Hoi4Gen>(activeGenerator))
      generator->onScenarioNamesEdited();

  if (const auto *module = getMapEditorModule()) {
    const auto changes = module->showCountryEditor(country, grid);
    if (auto generator = std::dynamic_pointer_cast<Hoi4Gen>(activeGenerator)) {
      if (auto hoi4Country =
              std::dynamic_pointer_cast<Rpx::Hoi4::Hoi4Country>(country)) {
        if (changes & Rpx::UI::IdentityChanged)
          generator->onCountryIdentityEdited(*hoi4Country);
        if (changes & Rpx::UI::PoliticsChanged)
          generator->onCountryPoliticsEdited(*hoi4Country);
      }
      if (changes & Rpx::UI::EconomyChanged)
        generator->onMilitaryConfigurationChanged();
    }
  }

  ImVec4 color = ImVec4(country->colour.getRed() / 255.0f,
                        country->colour.getGreen() / 255.0f,
                        country->colour.getBlue() / 255.0f, 1.0f);
  ImGui::Text("%-*s", 25, "Colour");
  ImGui::SameLine();
  if (ImGui::ColorEdit3("##color", &color.x,
                        ImGuiColorEditFlags_NoInputs |
                            ImGuiColorEditFlags_NoLabel)) {
    country->colour =
        Fwg::Gfx::Colour(color.x * 255.0, color.y * 255.0, color.z * 255.0);
    if (activeGenerator->hasWorldImageData(Fwg::Cfg::Values()))
      activeGenerator->visualiseCountries(activeGenerator->countryMap,
                                          activeGenerator->worldMap);
    refreshMapEditorVisualization();
  }
  ImGui::EndChild();
  ImGui::PopStyleColor();
}

void GUI::showGenericStateEditor(
    const std::shared_ptr<Arda::ArdaRegion> &state) {
  ImGui::SetNextItemOpen(true, ImGuiCond_FirstUseEver);
  if (!ImGui::CollapsingHeader("State Editing")) {
    return;
  }

  ImGui::Spacing();
  ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(80, 50, 120, 100));
  ImGui::BeginChild("StateEdit", ImVec2(0, 300), true, ImGuiWindowFlags_None);
  ImGui::SeparatorText("State Details");
  Fwg::UI::Elements::GridLayout grid(2, scaled(180.0f), scaled(12.0f),
                                     scaled(180.0f));
  if (grid.AddInputText("State Name", &state->name))
    if (auto generator = std::dynamic_pointer_cast<Hoi4Gen>(activeGenerator))
      generator->onScenarioNamesEdited();
  if (state->owner) {
    grid.AddText("Owner", "%s", state->owner->tag.c_str());
  }
  {
    Fwg::UI::PrerequisiteGuard populationGuard{
        Arda::PrerequisiteChecker::canEditPopulation(*activeGenerator)};
    double population = state->totalPopulation;
    if (grid.AddInputDouble("Population", &population, 0.0, 1000000000.0)) {
      activeGenerator->setRegionPopulation(state, population);
    }
  }
  if (const auto *module = getMapEditorModule()) {
    const auto changes = module->showStateEditor(state, grid);
    if (auto generator = std::dynamic_pointer_cast<Hoi4Gen>(activeGenerator)) {
      if (changes & Rpx::UI::EconomyChanged) {
        using namespace Rpx::Hoi4;
        unsigned affected = 0;
        if (changes & Rpx::UI::ArmsFactoriesChanged)
          affected |= UpdateArmy | UpdateAir | UpdateFactions;
        if (changes & Rpx::UI::DockyardsChanged)
          affected |= UpdateNavy | UpdateFactions;
        if (changes & Rpx::UI::CivilianFactoriesChanged)
          affected |= UpdateFactions;
        generator->onStateEconomyEdited(affected);
      }
      if (changes & Rpx::UI::ResourcesChanged)
        generator->onStateResourcesEdited();
    }
  }
  ImGui::EndChild();
  ImGui::PopStyleColor();
}

void GUI::showGenericAreaNameEditor(
    const std::shared_ptr<Fwg::Areas::Area> &area, const char *label) {
  if (!area) {
    ImGui::Text("Select a %s on the map to edit its name.", label);
    return;
  }

  ImGui::SeparatorText(label);
  ImGui::Text("ID: %d", area->ID);
  ImGui::SetNextItemWidth(scaled(260.0f));
  ImGui::InputText((std::string("Name##") + label).c_str(), &area->name);
}

void GUI::showGenericContinentSummary(
    const std::shared_ptr<Arda::ArdaContinent> &continent,
    Fwg::UI::Elements::GridLayout &grid) {
  if (!continent) {
    return;
  }

  double population = 0.0;
  double gdp = 0.0;
  std::map<std::string, double> resources;
  for (const auto &region : continent->ardaRegions) {
    if (!region) {
      continue;
    }
    population += region->totalPopulation;
    gdp += region->gdp;
    for (const auto &[name, resource] : region->resources) {
      resources[name] += resource.amount;
    }
  }

  grid.AddText("Continent Summary", "%s", "");
  grid.AddText("Regions", "%zu", continent->ardaRegions.size());
  grid.AddText("Provinces", "%zu", continent->ardaProvinces.size());
  grid.AddText("Population", "%.0f", population);
  grid.AddText("GDP", "%.2f", gdp);
  grid.AddText("Economic Activity Share", "%.2f%%",
               continent->worldEconomicActivityShare * 100.0);
  if (!resources.empty()) {
    grid.AddText("Resources", "%s", "");
    for (const auto &[name, amount] : resources) {
      grid.AddText(name.c_str(), "%.0f", amount);
    }
  }
}

void GUI::applyCountryBorderPaint(
    const std::shared_ptr<Arda::ArdaRegion> &state) {
  if (!mapEditorState.drawBorders ||
      mapEditorState.borderPaintCountryTag.empty()) {
    return;
  }
  const auto country = activeGenerator->ardaData.countries.find(
      mapEditorState.borderPaintCountryTag);
  if (country == activeGenerator->ardaData.countries.end() || state->isSea() ||
      state->isLake() || state->owner == country->second) {
    return;
  }
  if (state->owner) {
    state->owner->removeRegion(state);
  }
  state->owner = country->second;
  country->second->addRegion(state);
  if (auto generator = std::dynamic_pointer_cast<Hoi4Gen>(activeGenerator))
    generator->onCountryTerritoryEdited();
  if (activeGenerator->hasWorldImageData(Fwg::Cfg::Values()))
    activeGenerator->visualiseCountries(activeGenerator->countryMap,
                                        activeGenerator->worldMap, state->ID);
  refreshMapEditorVisualization();
}

void GUI::refreshMapEditorVisualization() {
  Arda::UI::VisualLayerPreset preset;
  switch (mapEditorState.activeLayer) {
  case Rpx::UI::MapEditorLayer::Countries:
    preset = Arda::UI::VisualLayerPreset::Countries;
    break;
  case Rpx::UI::MapEditorLayer::States:
    preset = Arda::UI::VisualLayerPreset::States;
    break;
  case Rpx::UI::MapEditorLayer::Provinces:
    preset = Arda::UI::VisualLayerPreset::Provinces;
    break;
  case Rpx::UI::MapEditorLayer::Locations:
    preset = Arda::UI::VisualLayerPreset::Locations;
    break;
  case Rpx::UI::MapEditorLayer::Continents:
    preset = Arda::UI::VisualLayerPreset::Continents;
    break;
  case Rpx::UI::MapEditorLayer::StrategicRegions:
    preset = Arda::UI::VisualLayerPreset::StrategicRegions;
    break;
  default:
    Fwg::Utils::Logging::logLine("Skipping unknown map editor layer");
    return;
  }
  auto &config = Fwg::Cfg::Values();
  if (Fwg::Gfx::isCurrentVisualizationDimensions(config.width, config.height,
                                                 config.processingArea)) {
    uiContext.imageContext.updateImage(
        0, Arda::UI::renderVisualLayers(
               *activeGenerator, config.width, config.height, config,
               activeGenerator->areaGenerationContext(config),
               Arda::UI::createVisualLayerPreset(preset)));
  } else {
    Fwg::Utils::Logging::logLine(
        "Skipping map editor visualization: map dimensions are stale");
    uiContext.imageContext.updateImage(0, Fwg::Gfx::Image());
  }
  uiContext.imageContext.updateImage(1, Fwg::Gfx::Image());
}

void GUI::countryEdit() {
  processMapEditorSelection();
  const auto state = getSelectedMapEditorState();
  if (!state) {
    return;
  }

  const auto country = getSelectedMapEditorCountry(state);
  if (country) {
    showGenericCountryEditor(country);
  }
  applyCountryBorderPaint(state);
  showGenericStateEditor(state);
}

void GUI::stateEdit() {
  processMapEditorSelection();
  const auto state = getSelectedMapEditorState();
  if (!state) {
    return;
  }
  showGenericStateEditor(state);
}

void GUI::showMapEditorLayer() {
  switch (mapEditorState.activeLayer) {
  case Rpx::UI::MapEditorLayer::Countries:
    countryEdit();
    break;
  case Rpx::UI::MapEditorLayer::States:
    stateEdit();
    break;
  case Rpx::UI::MapEditorLayer::Provinces:
    processMapEditorSelection();
    showGenericAreaNameEditor(getSelectedMapEditorProvince(), "Province");
    break;
  case Rpx::UI::MapEditorLayer::Locations:
    processMapEditorSelection();
    if (ImGui::Button("Re-derive location names from languages")) {
      for (const auto &region : activeGenerator->ardaData.areaData.regions) {
        if (!region) {
          continue;
        }
        const auto culture = region->getPrimaryCulture();
        if (!culture || !culture->language) {
          continue;
        }
        for (const auto &location : region->locations) {
          if (location) {
            location->name = culture->language->generateAreaName("");
          }
        }
      }
    }
    showGenericAreaNameEditor(getSelectedMapEditorLocation(), "Location");
    break;
  case Rpx::UI::MapEditorLayer::Continents:
    processMapEditorSelection();
    if (const auto continent = getSelectedMapEditorContinent()) {
      showGenericAreaNameEditor(continent, "Continent");
      Fwg::UI::Elements::GridLayout grid(2, scaled(180.0f), scaled(12.0f),
                                         scaled(180.0f));
      showGenericContinentSummary(continent, grid);
      if (const auto *module = getMapEditorModule()) {
        module->showContinentAggregates(continent, grid);
      }
    } else {
      showGenericAreaNameEditor(nullptr, "Continent");
    }
    break;
  case Rpx::UI::MapEditorLayer::StrategicRegions:
    ImGui::TextUnformatted(
        "Strategic-region editing is available in the Strategic Regions tab.");
    break;
  }
}

void GUI::countryDrag() {
  // drag event
  if (uiContext.triggeredDrag) {
    const auto &cfg = Fwg::Cfg::Values();
    uiContext.triggeredDrag = false;
    if (uiContext.draggedFile.find(".txt") != std::string::npos) {
      if (uiContext.draggedFile.find("states.txt") != std::string::npos ||
          uiContext.draggedFile.find("stateMappings.txt") !=
              std::string::npos) {
        Fwg::Utils::Logging::logLine(
            "Applying state input from file: ",
            Fwg::Utils::userFilter(uiContext.draggedFile, cfg.username));
        std::vector<std::pair<std::shared_ptr<Arda::ArdaRegion>, double>>
            previousPopulation;
        if (Arda::PrerequisiteChecker::canEditPopulation(*activeGenerator)
                .ready())
          for (const auto &state : activeGenerator->ardaData.areaData.regions)
            if (state && state->isLand() && !state->ardaProvinces.empty())
              previousPopulation.emplace_back(state, state->totalPopulation);
        activeGenerator->regionMappingPath = uiContext.draggedFile;
        activeGenerator->applyRegionInput();
        std::erase_if(previousPopulation, [](const auto &entry) {
          return entry.first->totalPopulation == entry.second;
        });
        for (auto &[state, previous] : previousPopulation)
          std::swap(state->totalPopulation, previous);
        for (const auto &[state, imported] : previousPopulation)
          activeGenerator->setRegionPopulation(state, imported);
        if (auto generator =
                std::dynamic_pointer_cast<Hoi4Gen>(activeGenerator))
          generator->onStateEconomyEdited();

      } else if (uiContext.draggedFile.find("countries.txt") !=
                     std::string::npos ||
                 uiContext.draggedFile.find("countryMappings.txt") !=
                     std::string::npos) {
        Fwg::Utils::Logging::logLine(
            "Applying country input from file: ",
            Fwg::Utils::userFilter(uiContext.draggedFile, cfg.username));
        loadCountryInput(uiContext.draggedFile, true);
      } else {
        Fwg::Utils::Logging::logLine(
            "No valid file dragged in, the filename must either be "
            "states.txt, stateMappings.txt, countries.txt or "
            "countryMappings.txt");
      }
    } else {
      if (activeGenerator->gameType == GameType::Hoi4 &&
          activeGenerator->hasCountriesData()) {
        pendingCountryImage = uiContext.draggedFile;
      } else {
        loadCountryInput(uiContext.draggedFile, false);
      }
    }
  }
  if (!pendingCountryImage.empty()) {
    ImGui::TextWrapped("Importing this map replaces country boundaries and "
                       "existing country edits.");
    if (ImGui::Button("Replace country map")) {
      loadCountryInput(pendingCountryImage, false);
      pendingCountryImage.clear();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel map replacement")) {
      pendingCountryImage.clear();
    }
  }
}

void GUI::showCountryEditorControls() {
  const char *editorLayers[] = {"Countries", "States",     "Provinces",
                                "Locations", "Continents", "Strategic Regions"};
  auto selectedLayer = static_cast<int>(mapEditorState.activeLayer);
  ImGui::SetNextItemWidth(scaled(200.0f));
  if (ImGui::Combo("Editor layer", &selectedLayer, editorLayers,
                   IM_ARRAYSIZE(editorLayers))) {
    mapEditorState.activeLayer =
        static_cast<Rpx::UI::MapEditorLayer>(selectedLayer);
    switch (mapEditorState.activeLayer) {
    case Rpx::UI::MapEditorLayer::Provinces:
      mapEditorState.selectedProvinceID = -1;
      break;
    case Rpx::UI::MapEditorLayer::Locations:
      mapEditorState.selectedLocationID = -1;
      break;
    case Rpx::UI::MapEditorLayer::Continents:
      mapEditorState.selectedContinentID = -1;
      break;
    default:
      break;
    }
    refreshMapEditorVisualization();
  }
  if (mapEditorState.activeLayer == Rpx::UI::MapEditorLayer::States) {
    mapEditorState.drawBorders = false;
  } else if (activeGenerator->gameType != GameType::Hoi4) {
    ImGui::Checkbox("Draw-borders", &mapEditorState.drawBorders);
  }
}
void GUI::showCountryEditorContents() {
  countryDrag();
  showMapEditorLayer();
}
void GUI::onCountryTabActivated() { refreshMapEditorVisualization(); }

void GUI::onCountryImportCompleted() {
  mapEditorState.selectedCountryTag.clear();
  mapEditorState.borderPaintCountryTag.clear();
  refreshMapEditorVisualization();
}
