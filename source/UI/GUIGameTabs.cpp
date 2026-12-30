#include "UI/GUI.h"
#include "UI/Hoi4UI.h"
#include "UI/RpxPrerequisiteChecker.h"
#include "eu5/Eu5Generator.h"
#include "hoi4/Hoi4PrerequisiteChecker.h"
#include "misc/cpp/imgui_stdlib.h"
#include "rendering/ArdaVisualisation.h"
#include "utils/ContainerUtils.h"
#include "vic3/Splnet.h"
#include "vic3/Vic3Generator.h"

namespace {
void pathWarning(std::exception e, const Rpx::ModGenerator &generator) {
  Fwg::Utils::Logging::logLine(
      "Error in writing files: ", e.what(),
      " you probably have misconfigured paths to the mods directory. "
      "According to you, this is located at the following path: ",
      generator.pathcfg.gameModPath);
  Fwg::Utils::Logging::logLine("The path to the mod folder is set to ",
                               generator.pathcfg.gameModsDirectory,
                               " while the path to the game is set to ",
                               generator.pathcfg.gamePath);
  Fwg::Utils::Logging::logLine(
      "Please check if the paths are correct, and if the mod folder is "
      "located in the mods directory of the game. You may now "
      "reconfigure the paths in the first tab and then try to export "
      "again.");
}

} // namespace

void GUI::showHoi4Exports() {
  const auto generator = getGeneratorPointer<Hoi4Gen>();
  auto &options = generator->modConfig.exportOptions;
  ImGui::Checkbox("Generated countries", &options.generatedCountries);
  ImGui::Checkbox("Custom AI and national systems",
                  &options.customAiAndNationalSystems);
  ImGui::Checkbox("Custom decisions", &options.customDecisions);
  ImGui::Checkbox("Focus trees, events and diplomacy",
                  &options.focusTreesEventsAndDiplomacy);
  using Checks = Rpx::Hoi4::PrerequisiteChecker;
  const bool needsCountryCompletion =
      options.generatedCountries && generator->hasCountriesData() &&
      (!generator->hasCountryDetailsData() || !generator->hasMilitaryData());
  auto preflightOptions = options;
  if (needsCountryCompletion)
    preflightOptions.generatedCountries = false;
  auto prerequisites = Checks::canExportMod(*generator, preflightOptions);
  if (needsCountryCompletion) {
    const auto completion = Checks::canGenerateCountryDetails(*generator);
    prerequisites.missing.insert(prerequisites.missing.end(),
                                 completion.missing.begin(),
                                 completion.missing.end());
  }
  if (!validatedPaths)
    prerequisites.missing.push_back(
        {"Game paths", "Configure valid game and output paths"});
  if (prerequisites.ready())
    ImGui::TextUnformatted(needsCountryCompletion
                               ? "Export will fill missing country details and "
                                 "keep imported politics."
                               : "Ready for export");
  else
    for (const auto &missing : prerequisites.missing)
      ImGui::TextWrapped("%s", std::string(missing.message).c_str());

  {
    Fwg::UI::PrerequisiteGuard guard{prerequisites};
    if (ImGui::Button("Export complete mod")) {
      uiContext.asyncContext.runAsync(
          [generator, options, needsCountryCompletion] {
            try {
              if (needsCountryCompletion)
                generator->completeCountryDetails();
              Checks::require(Checks::canExportMod(*generator, options),
                              "Export complete mod");
              generator->finaliseData(options);
              if (!generator->createPaths())
                return false;
              generator->writeImages();
              generator->writeTextFiles(options);
              generator->writeLocalisation(options);
              generator->printStatistics();
            } catch (const std::exception &error) {
              pathWarning(error, *generator);
              return false;
            }
            return true;
          });
    }
  }
  if (ImGui::CollapsingHeader("Individual map files")) {
    Fwg::PrerequisiteResult paths;
    if (!validatedPaths)
      paths.missing.push_back(
          {"Game paths", "Configure valid game and output paths"});
    Fwg::UI::PrerequisiteGuard pathGuard{paths};
    auto mapExport = [&](const char *label) {
      if (!ImGui::Button(label))
        return false;
      std::error_code error;
      std::filesystem::create_directories(
          std::filesystem::path(generator->pathcfg.gameModPath) / "map", error);
      if (error)
        Fwg::Utils::Logging::logLine("Could not create map output folder: ",
                                     error.message());
      return !error;
    };
    {
      Fwg::UI::PrerequisiteGuard imageGuard{
          Rpx::Hoi4::PrerequisiteChecker::canExportHeightmap(*generator)};
      if (mapExport("Export heightmap.bmp")) {
        generator->getImageExporter().dump8BitHeightmap(
            generator->terrainData.detailedHeightMap,
            generator->pathcfg.gameModPath + "map/heightmap", "heightmap");
      }
    }
    {
      Fwg::UI::PrerequisiteGuard imageGuard{
          Rpx::Hoi4::PrerequisiteChecker::canExportNormalMap(*generator)};
      if (mapExport("Export world_normal.bmp")) {
        generator->getImageExporter().dumpWorldNormal(
            Fwg::Gfx::displaySobelMap(
                generator->terrainData.sobelData,
                Fwg::Cfg::Values().visualizationContext()),
            generator->pathcfg.gameModPath + "map/world_normal.bmp", false);
      }
    }
    {
      Fwg::UI::PrerequisiteGuard imageGuard{
          Rpx::Hoi4::PrerequisiteChecker::canExportTerrain(*generator)};
      if (mapExport("Export terrain.bmp")) {
        generator->getImageExporter().dump8BitTerrain(
            generator->terrainData, generator->climateData,
            generator->ardaData.civLayer,
            generator->pathcfg.gameModPath + "map/terrain.bmp", "terrain",
            false);
      }
    }
    {
      Fwg::UI::PrerequisiteGuard imageGuard{
          Rpx::Hoi4::PrerequisiteChecker::canExportProvinces(*generator)};
      if (mapExport("Export provinces.bmp")) {
        Fwg::Gfx::Bmp::save(
            generator->provinceMap,
            (generator->pathcfg.gameModPath + ("map/provinces.bmp")).c_str());
      }
    }
    {
      Fwg::UI::PrerequisiteGuard imageGuard{
          Rpx::Hoi4::PrerequisiteChecker::canExportTrees(*generator)};
      if (mapExport("Export treemap.bmp")) {
        generator->getImageExporter().dump8BitTrees(
            generator->terrainData, generator->climateData,
            generator->ardaData.civLayer,
            generator->pathcfg.gameModPath + "map/trees.bmp", "trees", false);
      }
    }
    {
      Fwg::UI::PrerequisiteGuard imageGuard{
          Rpx::Hoi4::PrerequisiteChecker::canExportTerrainColourmap(
              *generator)};
      if (mapExport("Export colormap_rgb_cityemissivemask_a.dds")) {
        generator->getImageExporter().dumpTerrainColourmap(
            Arda::Gfx::displayWorldMap(*generator, Fwg::Cfg::Values(), false),
            generator->ardaData.civLayer, generator->pathcfg.gameModPath,
            "map/terrain/colormap_rgb_cityemissivemask_a.dds",
            gli::format::FORMAT_BGRA8_UNORM_PACK8, 2, false);
      }
    }
  }
}

int GUI::showVic3Configure(std::shared_ptr<Vic3Gen> generator) {
  ImGui::SeparatorText("Resource Configuration");
  ImGui::TextWrapped(
      "Configure amount and distribution of resources. "
      "Do NOT remove the checkmark in the random field if preselected.");

  auto &resourceConfigs = generator->getResConfigs();

  {
    Fwg::UI::Elements::GridLayout grid(3, scaled(180.0f), scaled(12.0f));

    for (size_t i = 0; i < resourceConfigs.size(); ++i) {
      ImGui::PushID(Fwg::Utils::Containers::checkedSizeToInt(i));

      ImGui::Text("%-*s", 20, resourceConfigs[i].name.c_str());
      ImGui::SameLine();

      ImGui::PushItemWidth(scaled(120.0f));
      ImGui::InputFloat("##prevalence", &resourceConfigs[i].resourcePrevalence);
      ImGui::PopItemWidth();

      ImGui::SameLine();
      ImGui::Checkbox("##random", &resourceConfigs[i].random);

      ImGui::PopID();

      grid.NextRow();
    }
  }

  return 0;
}

void GUI::showSplineTab() {
  if (Fwg::UI::Elements::BeginMainTabItem("Splines")) {
    uiContext.tabSwitchEvent();

    // drag event is ignored here
    if (uiContext.triggeredDrag) {
      Rpx::Vic3::Splnet spline;
      spline.parseFile(uiContext.draggedFile);

      spline.writeFile(uiContext.draggedFile + "overwrite");
      uiContext.triggeredDrag = false;
    }
    ImGui::EndTabItem();
  }
}

int GUI::showVic3Finalise() {
  if (Fwg::UI::Elements::BeginMainTabItem("Finalise")) {
    uiContext.tabSwitchEvent();
    ImGui::Text("This will finish generating the mod and write it to the "
                "configured paths");
    const auto &generator = getGeneratorPointer<Rpx::Vic3::Generator>();
    if (generator->ardaData.areaData.superRegions.size()) {
      if (ImGui::Button("Export mod")) {
        uiContext.asyncContext.runAsync([generator, this]() {
          // Vic3 specifics:
          generator->distributeResources();
          generator->mapCountries();
          if (!generator->importData(generator->pathcfg.gamePath + "/game/")) {
            Fwg::Utils::Logging::logLine(
                "ERROR: Could not import data from game "
                "folder. The export has FAILED. You "
                "must fix the path to the game, then try again");
            return false;
          } else {
            // handle basic development, tech level, policies,
            generator->generateCountrySpecifics();
            generator->diplomaticRelations();
            generator->createMarkets();
            generator->calculateNeeds();
            generator->distributeBuildings();
            try {
              generator->writeSplnet();
              generator->writeImages();
              generator->writeTextFiles(true);
            } catch (std::exception &e) {
              pathWarning(e, *generator);
              return false;
            }
            generator->printStatistics();
          }
          return true;
        });
      }
    } else {
      ImGui::Text("Generate strategic regions first before exporting the mod");
    }
    // drag event is ignored here
    if (uiContext.triggeredDrag) {
      uiContext.triggeredDrag = false;
    }
    ImGui::EndTabItem();
  }

  return 0;
}

void GUI::showEu5Finalise() {
  if (Fwg::UI::Elements::BeginMainTabItem("Finalise")) {
    uiContext.tabSwitchEvent();
    ImGui::Text("This will finish generating the mod and write it to the "
                "configured paths");
    const auto &generator = getGeneratorPointer<Rpx::Eu5::Generator>();
    if (generator->ardaData.areaData.superRegions.size()) {
      if (ImGui::Button("Export mod")) {
        uiContext.asyncContext.runAsync([generator]() {
          generator->writeImages();
          return true;
        });
      }
    } else {
      ImGui::Text("Generate strategic regions first before exporting the mod");
    }
    // drag event is ignored here
    if (uiContext.triggeredDrag) {
      uiContext.triggeredDrag = false;
    }
    ImGui::EndTabItem();
  }
}

void GUI::showHoi4Scenario(Fwg::Cfg &cfg) {
  using namespace Rpx::Hoi4;
  if (!Fwg::UI::Elements::BeginMainTabItem("Scenario"))
    return;
  if (uiContext.tabSwitchEvent(true))
    onCountryTabActivated();

  const auto generator = getGeneratorPointer<Hoi4Gen>();
  const auto pendingUpdates = generator->pendingOptionalUpdates();
  auto row = [&](const char *name, bool available, unsigned update) {
    if (!available)
      ImGui::Text("%s: Missing", name);
    else if (pendingUpdates & update)
      ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.25f, 1.0f),
                         "%s: Optional regeneration available", name);
    else
      ImGui::Text("%s: Ready", name);
  };
  static std::string replacementReview;
  auto action = [this, generator](const char *label, std::string description,
                                  Fwg::PrerequisiteResult prerequisites,
                                  auto operation, bool replacesData = true) {
    Fwg::UI::PrerequisiteGuard guard{prerequisites};
    auto run = [&] {
      const std::string_view command(label);
      const auto reroll = command.starts_with("Regenerate") ||
                          command.starts_with("Redistribute") ||
                          command.starts_with("Rebuild");
      uiContext.asyncContext.runAsync(
          [generator, operation, reroll] {
            auto &config = Fwg::Cfg::Values();
            if (reroll && config.randomSeed)
              config.reRandomize();
            operation(*generator);
            return true;
          },
          [this](Fwg::UI::TaskResult::Outcome) {
            refreshMapEditorVisualization();
          });
    };
    ImGui::PushID(label);
    if (ImGui::Button(label)) {
      if (replacesData)
        replacementReview = label;
      else
        run();
    }
    if (replacementReview == label) {
      ImGui::TextWrapped("%s", description.c_str());
      if (ImGui::Button("Replace")) {
        replacementReview.clear();
        run();
      }
      ImGui::SameLine();
      if (ImGui::Button("Cancel"))
        replacementReview.clear();
    } else if (!description.empty() && ImGui::IsItemHovered()) {
      ImGui::SetTooltip("%s", description.c_str());
    }
    ImGui::PopID();
  };

  const auto economy = generator->hasStateEconomyData();
  const auto military = generator->hasMilitaryData();
  const auto hasAuthoredFactions =
      generator->hoi4StateSnapshot().factionsAuthored ||
      std::ranges::any_of(generator->modData.factions,
                          [](const auto &f) { return f && f->authored; });
  const auto hasAuthoredResources =
      std::ranges::any_of(generator->modData.hoi4States,
                          [](const auto &s) { return s->authoredResources; });
  const auto hasAuthoredIndustry =
      std::ranges::any_of(generator->modData.hoi4States,
                          [](const auto &s) { return s->authoredFactories; });
  const auto hasAuthoredConvoys =
      std::ranges::any_of(generator->modData.hoi4Countries, [](const auto &c) {
        return c->hasImportedField(16);
      });
  auto selectCountry = [&](bool showDropdown =
                               true) -> std::shared_ptr<Hoi4Country> {
    mapEditorState.drawBorders = false;
    processMapEditorSelection();
    auto country = std::dynamic_pointer_cast<Hoi4Country>(
        getSelectedMapEditorCountry(getSelectedMapEditorState()));
    if (showDropdown &&
        ImGui::BeginCombo("Country",
                          country ? country->name.c_str() : "Select country")) {
      for (const auto &[tag, item] : generator->ardaData.countries) {
        ImGui::PushID(tag.c_str());
        if (ImGui::Selectable((tag + "  " + item->name).c_str(),
                              item == country)) {
          mapEditorState.selectedCountryTag = tag;
          country = std::dynamic_pointer_cast<Hoi4Country>(item);
        }
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
    return country;
  };
  showCountryEditorControls();
  Fwg::UI::Areas::areaInputSelector(cfg);
  ImGui::SeparatorText("Readiness overview");
  row("Countries", generator->hasCountriesData(), 0);
  row("State economy", economy, UpdateIndustry);
  row("Resources", generator->hasStateResourcesData(), UpdateResources);
  row("Technologies", military, UpdateTechnology);
  row("Army", military, UpdateArmy);
  row("Navy", military, UpdateNavy);
  row("Air force", military, UpdateAir);
  row("Factions", !generator->modData.factions.empty(), UpdateFactions);
  if (Fwg::UI::Elements::BeginSubTabBar("Scenario sections")) {
    if (Fwg::UI::Elements::BeginSubTabItem("Overview")) {
      countryDrag();
      if (ImGui::Button("Complete scenario")) {
        uiContext.asyncContext.runAsync(
            [generator] { return generator->completeScenario(); },
            [this](Fwg::UI::TaskResult::Outcome) {
              onCountryImportCompleted();
            });
      }
      ImGui::TextWrapped("Complete scenario fills missing data. Drag a country "
                         "map or mapping file here to import it.");
      struct OptionalGroup {
        const char *name;
        unsigned bit;
        bool authored;
        Fwg::PrerequisiteResult prerequisites;
      };
      const auto forcePrerequisites =
          PrerequisiteChecker::canRegenerateForces(*generator);
      const std::array groups{
          OptionalGroup{
              "Industry", UpdateIndustry, hasAuthoredIndustry,
              PrerequisiteChecker::canGenerateStateEconomy(*generator)},
          OptionalGroup{"Resources", UpdateResources, hasAuthoredResources,
                        PrerequisiteChecker::canGenerateResources(*generator)},
          OptionalGroup{"Technologies and all forces", UpdateTechnology,
                        hasAuthoredConvoys, forcePrerequisites},
          OptionalGroup{"Army", UpdateArmy, false, forcePrerequisites},
          OptionalGroup{"Navy", UpdateNavy, hasAuthoredConvoys,
                        forcePrerequisites},
          OptionalGroup{"Air force", UpdateAir, false, forcePrerequisites},
          OptionalGroup{"Factions", UpdateFactions, hasAuthoredFactions,
                        PrerequisiteChecker::canRebuildFactions(*generator)}};
      static unsigned optionalSelection = 0;
      static bool reviewOptionals = false;
      ImGui::BeginDisabled(!pendingUpdates);
      if (ImGui::Button("Recalculate all optionals")) {
        reviewOptionals = true;
        optionalSelection = 0;
        for (const auto &group : groups)
          if ((pendingUpdates & group.bit) && !group.authored &&
              group.prerequisites.ready())
            optionalSelection |= group.bit;
      }
      ImGui::EndDisabled();
      if (reviewOptionals) {
        optionalSelection &= pendingUpdates;
        for (const auto &group : groups) {
          if (!(pendingUpdates & group.bit))
            continue;
          if (!group.prerequisites.ready())
            optionalSelection &= ~group.bit;
          bool selected = (optionalSelection & group.bit) != 0;
          const bool includedWithTechnology =
              (optionalSelection & UpdateTechnology) &&
              (group.bit & UpdateMilitary);
          selected |= includedWithTechnology;
          ImGui::BeginDisabled(!group.prerequisites.ready() ||
                               includedWithTechnology);
          if (ImGui::Checkbox(group.name, &selected)) {
            if (selected)
              optionalSelection |= group.bit;
            else
              optionalSelection &= ~group.bit;
          }
          ImGui::EndDisabled();
          if (group.authored) {
            ImGui::SameLine();
            ImGui::TextUnformatted("Replaces imported or edited data");
          }
          for (const auto &missing : group.prerequisites.missing)
            ImGui::TextWrapped("%s", std::string(missing.message).c_str());
        }
        ImGui::BeginDisabled(!optionalSelection);
        if (ImGui::Button("Recalculate selected")) {
          const auto updates = optionalSelection;
          reviewOptionals = false;
          uiContext.asyncContext.runAsync(
              [generator, updates] {
                auto &config = Fwg::Cfg::Values();
                if (config.randomSeed)
                  config.reRandomize();
                generator->recalculateOptionals(updates);
                return true;
              },
              [this](Fwg::UI::TaskResult::Outcome) {
                refreshMapEditorVisualization();
              });
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
          reviewOptionals = false;
      }
      ImGui::SeparatorText("Export");
      showHoi4Exports();
      if (ImGui::Button("Export country and state mappings")) {
        const auto output = cfg.mapsPath + "areas/";
        Arda::Countries::saveCountries(generator->ardaData.countries, output);
        Arda::Areas::saveRegions(
            generator->ardaData.areaData.regions, output,
            Arda::Gfx::visualiseRegions(generator->ardaData.areaData.regions));
      }
      ImGui::EndTabItem();
    }
    if (Fwg::UI::Elements::BeginSubTabItem("States")) {
      mapEditorState.drawBorders = false;
      if (!economy)
        action(
            "Generate state economy", {},
            PrerequisiteChecker::canGenerateStateEconomy(*generator),
            [](auto &g) { g.generateStateEconomy(true, true, true, true); },
            false);
      if (economy) {
        const auto authored = std::ranges::count_if(
            generator->modData.hoi4States, [](const auto &state) {
              return state && state->authoredFactories;
            });
        action(
            "Redistribute industry",
            "Replace factories and dockyards everywhere. This includes " +
                std::to_string(authored) +
                " states with imported or edited factories. Existing forces "
                "stay in place.",
            PrerequisiteChecker::canGenerateStateEconomy(*generator),
            [](auto &g) { g.regenerateStateEconomy(); }, authored != 0);
        action(
            "Regenerate infrastructure",
            "Replace infrastructure and categories in all states.",
            PrerequisiteChecker::canGenerateStateEconomy(*generator),
            [](auto &g) { g.generateStateEconomy(false, true, false, false); },
            std::ranges::any_of(
                generator->modData.hoi4States,
                [](const auto &s) { return s->authoredInfrastructure; }));
        action(
            "Recalculate building sites",
            "Rebuild building sites and naval bases.",
            PrerequisiteChecker::canGenerateStateEconomy(*generator),
            [](auto &g) { g.generateStateEconomy(false, false, true, false); },
            false);
      }
      const auto hasResources = generator->hasStateResourcesData();
      action(
          hasResources ? "Regenerate resources" : "Generate resources",
          "Replace resource deposits in all states.",
          PrerequisiteChecker::canGenerateResources(*generator),
          [](auto &g) { g.generateStateResources(); }, hasAuthoredResources);
      showCountryEditorContents();
      ImGui::EndTabItem();
    }
    if (Fwg::UI::Elements::BeginSubTabItem("Countries")) {
      ImGui::Checkbox("Draw-borders", &mapEditorState.drawBorders);
      ImGui::SetNextItemWidth(scaled(200.0f));
      ImGui::InputInt("Number of countries for random distribution",
                      &generator->ardaConfig.numCountries);
      action(
          "Randomly distribute countries",
          "Replace all countries and their territory, including existing "
          "country edits.",
          Arda::PrerequisiteChecker::canGenerateCountries(*generator),
          [](auto &g) {
            Fwg::Cfg::Values().randomSeed = true;
            Fwg::Cfg::Values().reRandomize();
            g.generateCountries(g.ardaFactories.countryFactory);
          },
          !generator->ardaData.countries.empty());
      if (generator->civilisationGenerationMode ==
          Arda::ArdaGen::CivilisationGenerationMode::Simulation)
        action(
            "Derive countries from simulation",
            "Replace all countries and their territory using simulation "
            "results.",
            Arda::PrerequisiteChecker::canDeriveCountries(*generator),
            [](auto &g) { g.deriveCountries(g.ardaFactories.countryFactory); },
            !generator->ardaData.countries.empty());
      showCountryEditorContents();
      ImGui::EndTabItem();
    }
    if (Fwg::UI::Elements::BeginSubTabItem("Politics")) {
      const auto country = selectCountry();
      ImGui::SeparatorText("Overview");
      std::map<Arda::Utils::Ideology, int> governments;
      for (const auto &entry : generator->modData.hoi4Countries)
        if (!entry->ownedRegions.empty())
          ++governments[entry->ideology];
      for (const auto &[ideology, count] : governments)
        ImGui::Text("%s: %d",
                    Arda::Utils::ideologyToString.at(ideology).c_str(), count);
      if (country) {
        ImGui::Text(
            "%s: %s", country->name.c_str(),
            Arda::Utils::ideologyToString.at(country->ideology).c_str());
        ImGui::Text("Parties: %d%% fascist, %d%% democratic, %d%% communist, "
                    "%d%% neutral",
                    country->parties[0], country->parties[1],
                    country->parties[2], country->parties[3]);
        ImGui::Text("Stability %d%%   War support %d%%", country->stability,
                    country->warSupport);
        ImGui::Text("Elections: %s   Last election: %s",
                    country->allowElections ? "allowed" : "disabled",
                    country->lastElection.c_str());
        ImGui::TextWrapped("Laws: %s, %s, %s", country->conscriptionLaw.c_str(),
                           country->economyLaw.c_str(),
                           country->tradeLaw.c_str());
        if (ImGui::CollapsingHeader("Edit country politics") &&
            Rpx::UI::Hoi4::showPoliticsEditor(country))
          generator->onCountryPoliticsEdited(*country);
      }
      ImGui::SeparatorText("World generation");
      const auto hasPolitics = std::ranges::any_of(
          generator->modData.hoi4Countries, [](const auto &country) {
            return country->politicsInitialized ||
                   country->importedCountryFields;
          });
      const auto hasAppearance = std::ranges::any_of(
          generator->modData.hoi4Countries, [](const auto &country) {
            return !country->gfxCulture.empty() || !country->characters.empty();
          });
      const auto authoredPolitics = std::ranges::any_of(
          generator->modData.hoi4Countries, [](const auto &country) {
            return country->authoredPolitics ||
                   (country->importedCountryFields & 0xffc0u);
          });
      action(
          hasPolitics ? "Regenerate politics" : "Generate governments",
          "Replace existing politics, starting laws and political full names.",
          PrerequisiteChecker::canGeneratePolitics(*generator),
          [](auto &g) { g.regenerateCountryPolitics(); }, authoredPolitics);
      if (generator->civilisationGenerationMode ==
          Arda::ArdaGen::CivilisationGenerationMode::Simulation)
        action(
            "Apply simulation politics",
            "Replace political choices for countries with matching "
            "simulation polities.",
            PrerequisiteChecker::canApplySimulationPolitics(*generator),
            [](auto &g) { g.applySimulationPolitics(); }, authoredPolitics);
      action(
          hasAppearance ? "Regenerate characters and appearance"
                        : "Generate characters and appearance",
          "Replace character rosters and graphical cultures.",
          PrerequisiteChecker::canGenerateAppearance(*generator),
          [](auto &g) { g.regenerateCharactersAndAppearance(); },
          std::ranges::any_of(
              generator->modData.hoi4Countries,
              [](const auto &c) { return c->authoredAppearance; }));
      ImGui::EndTabItem();
    }
    if (Fwg::UI::Elements::BeginSubTabItem("Military")) {
      const auto country = selectCountry(false);
      ImGui::SeparatorText("Overview");
      std::size_t divisions = 0, ships = 0;
      long long aircraft = 0;
      for (const auto &entry : generator->modData.hoi4Countries) {
        divisions += entry->divisions.size();
        ships += entry->ships.size();
        for (const auto &wing : entry->airWings)
          aircraft += wing.amount;
      }
      ImGui::Text("World: %zu divisions, %zu ships, %lld aircraft", divisions,
                  ships, aircraft);
      if (country) {
        long long planes = 0;
        for (const auto &wing : country->airWings)
          planes += wing.amount;
        ImGui::Text("%s: %zu divisions, %zu ships, %lld aircraft",
                    country->name.c_str(), country->divisions.size(),
                    country->ships.size(), planes);
        if (ImGui::CollapsingHeader("Country force breakdown"))
          Rpx::UI::Hoi4::showMilitaryCountrySummary(*country);
      }
      if (ImGui::CollapsingHeader("Edit military settings")) {
        const std::array factors{
            &generator->modConfig.startingArmyStrengthFactor,
            &generator->modConfig.startingNavyStrengthFactor,
            &generator->modConfig.startingAirforceStrengthFactor};
        const std::array branches{UpdateArmy, UpdateNavy, UpdateAir};
        const char *names[] = {"Army strength", "Navy strength",
                               "Air strength"};
        {
          Fwg::UI::Elements::GridLayout grid(2, scaled(190.0f), scaled(12.0f));
          for (std::size_t i = 0; i < factors.size(); ++i)
            if (grid.AddInputFloat((std::string("Global ") + names[i]).c_str(),
                                   factors[i], 0.0f, 10.0f))
              generator->onMilitaryConfigurationChanged(branches[i]);
          if (grid.AddInputInt("Global research slots (-1 = formula)",
                               &generator->modConfig.researchSlotOverride, -1,
                               100))
            generator->updateResearchSlots();
          if (country) {
            for (std::size_t i = 0; i < factors.size(); ++i) {
              const auto label = std::string(names[i]) + " (-1 = global)";
              if (grid.AddInputFloat(label.c_str(),
                                     &country->forceStrengthOverrides[i], -1.0f,
                                     10.0f)) {
                if (country->forceStrengthOverrides[i] < 0)
                  country->forceStrengthOverrides[i] = -1;
                country->militaryUpdates |= branches[i];
              }
              grid.AddText((std::string(names[i]) + " in use").c_str(), "%.2f",
                           country->forceStrengthFactor(i, *factors[i]));
            }
            auto slots = country->hasImportedField(17) &&
                                 country->researchSlotOverride < 0
                             ? country->researchSlots
                             : country->researchSlotOverride;
            if (grid.AddInputInt("Country research slots (-1 = global)", &slots,
                                 -1, 100)) {
              country->importedCountryFields &= ~(1u << 17);
              country->researchSlotOverride = slots;
              generator->updateResearchSlots();
            }
            grid.AddText("Research slots in use", "%d", country->researchSlots);
          }
        }
      }
      row("Technologies", military, UpdateTechnology);
      row("Army", military, UpdateArmy);
      row("Navy", military, UpdateNavy);
      row("Air force", military, UpdateAir);
      if (!military) {
        if (!economy)
          ImGui::TextWrapped("Generate state economy in Scenario > States to "
                             "set the starting force budgets.");
        action(
            "Generate starting military", {},
            PrerequisiteChecker::canRecalculateMilitary(*generator),
            [](auto &g) { g.generateInitialMilitary(); }, false);
      } else {
        const auto prerequisites =
            PrerequisiteChecker::canRegenerateForces(*generator);
        action(
            "Regenerate military",
            "Replace army, navy and air forces using existing technologies.",
            prerequisites, [](auto &g) { g.regenerateCountryForces(); },
            hasAuthoredConvoys);
        if (country && !country->ownedRegions.empty()) {
          for (const auto &[label, branch] :
               {std::pair{"Regenerate selected army", UpdateArmy},
                std::pair{"Regenerate selected navy", UpdateNavy},
                std::pair{"Regenerate selected air force", UpdateAir}})
            action(
                label, "Replace this country's selected service.",
                prerequisites,
                [tag = country->tag, branch](auto &g) {
                  g.regenerateMilitaryBranches(branch, tag);
                },
                branch == UpdateNavy && country->hasImportedField(16));
        }
        if (ImGui::CollapsingHeader("Advanced regeneration")) {
          action(
              "Regenerate army",
              "Replace tank designs, division templates and deployed "
              "divisions.",
              prerequisites,
              [](auto &g) { g.regenerateMilitaryBranches(UpdateArmy); }, false);
          action(
              "Regenerate navy",
              "Replace ship classes, ships, fleets and convoys. Air forces "
              "can need an update.",
              prerequisites,
              [](auto &g) { g.regenerateMilitaryBranches(UpdateNavy); },
              hasAuthoredConvoys);
          action(
              "Regenerate air force",
              "Replace aircraft designs, air bases and wings.", prerequisites,
              [](auto &g) { g.regenerateMilitaryBranches(UpdateAir); }, false);
          action(
              "Regenerate technologies and forces",
              "Replace starting technologies and all three services.",
              prerequisites,
              [](auto &g) { g.recalculateCountryMilitaryData(); },
              hasAuthoredConvoys);
        }
      }
      ImGui::EndTabItem();
    }
    if (Fwg::UI::Elements::BeginSubTabItem("Diplomacy")) {
      const auto country = selectCountry(false);
      Rpx::UI::Hoi4::showFactionEditor(
          *generator, country ? country->tag : std::string{}, scaled(200.0f));
      static bool rebalanceGovernments = false;
      ImGui::Checkbox("Allow government changes when balancing",
                      &rebalanceGovernments);
      const auto hasFactions = !generator->modData.factions.empty();
      const auto factionPrerequisites =
          PrerequisiteChecker::canRebuildFactions(*generator);
      for (const auto &missing : factionPrerequisites.missing)
        ImGui::TextWrapped("%s", std::string(missing.message).c_str());
      action(
          hasFactions ? "Rebuild factions" : "Generate factions",
          rebalanceGovernments
              ? "Replace factions and allow up to four government changes."
              : "Replace factions using existing governments.",
          factionPrerequisites,
          [rebalance = rebalanceGovernments](auto &g) {
            g.rebuildFactions(rebalance);
          },
          hasAuthoredFactions || rebalanceGovernments);
      ImGui::EndTabItem();
    }
    Fwg::UI::Elements::EndSubTabBar();
  }
  ImGui::EndTabItem();
}
