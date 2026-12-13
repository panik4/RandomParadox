#include "UI/GUI.h"
#include "UI/Hoi4UI.h"
#include "UI/RpxPrerequisiteChecker.h"
#include "eu5/Eu5Generator.h"
#include "hoi4/Hoi4PrerequisiteChecker.h"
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

bool GUI::countryDetailsPending() const {
  const auto generator = std::dynamic_pointer_cast<Hoi4Gen>(activeGenerator);
  return generator && !generator->hasCountryDetailsData();
}

int GUI::showHoi4Finalise() {
  if (Fwg::UI::Elements::BeginMainTabItem("Finalise")) {
    uiContext.tabSwitchEvent();
    uiContext.helpContext.showHelpTextBox("Finalise");
    ImGui::Text("This will finish generating the mod and write it to the "
                "configured paths");
    auto generator = getGeneratorPointer<Rpx::Hoi4::Generator>();

    {
      ImGui::SeparatorText(
          "Export everything into a (hopefully) functional mod.");
      static bool writeScenarioDetails = true;

      ImGui::Checkbox("Write scenario details", &writeScenarioDetails);
      {
        Fwg::UI::PrerequisiteGuard exportGuard{
            Rpx::Hoi4::PrerequisiteChecker::canExportMod(*generator)};
        if (ImGui::Button("Export complete mod")) {
          const bool pathsAreValid = validatedPaths;
          uiContext.asyncContext.runAsync([this, generator, pathsAreValid]() {
            // now generate hoi4 specific stuff
            try {
              if (pathsAreValid) {
                if (!generator->createPaths())
                  return false;
              }
              // to recalc if state data was changed after country
              // generation
              generator->finaliseData();
              generator->writeImages();
              generator->writeTextFiles(writeScenarioDetails);
              generator->writeLocalisation();
              generator->printStatistics();
            } catch (std::exception &e) {
              pathWarning(e, *generator);
              return false;
            }
            return true;
          });
        }
      }
      ImGui::SeparatorText(
          "Separate exports, if you know what you're doing...");
      {
        Fwg::UI::PrerequisiteGuard imageGuard{
            Rpx::Hoi4::PrerequisiteChecker::canExportHeightmap(*generator)};
        if (ImGui::Button("Export heightmap.bmp")) {
          generator->getImageExporter().dump8BitHeightmap(
              generator->terrainData.detailedHeightMap,
              generator->pathcfg.gameModPath + "map/heightmap", "heightmap");
        }
      }
      {
        Fwg::UI::PrerequisiteGuard imageGuard{
            Rpx::Hoi4::PrerequisiteChecker::canExportNormalMap(*generator)};
        if (ImGui::Button("Export world_normal.bmp")) {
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
        if (ImGui::Button("Export terrain.bmp")) {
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
        if (ImGui::Button("Export provinces.bmp")) {
          Fwg::Gfx::Bmp::save(
              generator->provinceMap,
              (generator->pathcfg.gameModPath + ("map/provinces.bmp")).c_str());
        }
      }
      {
        Fwg::UI::PrerequisiteGuard imageGuard{
            Rpx::Hoi4::PrerequisiteChecker::canExportTrees(*generator)};
        if (ImGui::Button("Export treemap.bmp")) {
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
        if (ImGui::Button("Export colormap_rgb_cityemissivemask_a.dds")) {
          generator->getImageExporter().dumpTerrainColourmap(
              Arda::Gfx::displayWorldMap(*generator, Fwg::Cfg::Values()),
              generator->ardaData.civLayer, generator->pathcfg.gameModPath,
              "map/terrain/colormap_rgb_cityemissivemask_a.dds",
              gli::format::FORMAT_BGR8_UNORM_PACK32, 2, false);
        }
      }
    }
    // drag event is ignored here
    if (uiContext.triggeredDrag) {
      uiContext.triggeredDrag = false;
    }
    ImGui::EndTabItem();
  }

  return 0;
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

void GUI::showCountryGameActions(Fwg::Cfg &cfg) {
  if (activeGenerator->gameType == GameType::Hoi4) {
    auto hoi4Gen = getGeneratorPointer<Hoi4Gen>();
    {
      Fwg::UI::PrerequisiteGuard actionGuard{
          Rpx::Hoi4::PrerequisiteChecker::canGenerateStateData(*hoi4Gen)};
      if (ImGui::Button("Generate state data")) {
        uiContext.asyncContext.runAsync([hoi4Gen]() {
          hoi4Gen->regenerateStateData();
          return true;
        });
      }
    }
    {
      Fwg::UI::PrerequisiteGuard actionGuard{
          Rpx::Hoi4::PrerequisiteChecker::canGenerateStateEconomy(*hoi4Gen)};
      if (ImGui::Button("Regenerate state economy")) {
        uiContext.asyncContext.runAsync([hoi4Gen]() {
          hoi4Gen->regenerateStateEconomy();
          return true;
        });
      }
    }
    ImGui::SameLine();
    {
      Fwg::UI::PrerequisiteGuard actionGuard{
          Rpx::Hoi4::PrerequisiteChecker::canGenerateResources(*hoi4Gen)};
      if (ImGui::Button("Regenerate resources")) {
        uiContext.asyncContext.runAsync([hoi4Gen]() {
          hoi4Gen->generateStateResources();
          return true;
        });
      }
    }
    {
      Fwg::UI::PrerequisiteGuard actionGuard{
          Rpx::Hoi4::PrerequisiteChecker::canGenerateAppearance(*hoi4Gen)};
      if (ImGui::Button("Regenerate characters and appearance")) {
        uiContext.asyncContext.runAsync([hoi4Gen]() {
          hoi4Gen->regenerateCharactersAndAppearance();
          return true;
        });
      }
    }
    if (hoi4Gen->civilisationGenerationMode ==
        Arda::ArdaGen::CivilisationGenerationMode::Simulation) {
      Fwg::UI::PrerequisiteGuard actionGuard{
          Rpx::Hoi4::PrerequisiteChecker::canApplySimulationPolitics(*hoi4Gen)};
      if (ImGui::Button("Apply simulation politics")) {
        uiContext.asyncContext.runAsync([hoi4Gen]() {
          hoi4Gen->applySimulationPolitics();
          return true;
        });
      }
    }
    static bool rebalanceGovernments = false;
    ImGui::Checkbox("Allow government changes when balancing",
                    &rebalanceGovernments);
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip(
          "Fill missing ideologies and balance total country strength.\n"
          "Changes at most four governments per rebuild.\n"
          "When disabled, factions use existing governments, with a\n"
          "same-ideology leader even if there is no great power.");
    {
      Fwg::UI::PrerequisiteGuard actionGuard{
          Rpx::Hoi4::PrerequisiteChecker::canRebuildFactions(*hoi4Gen)};
      if (ImGui::Button("Rebuild factions")) {
        const bool rebalance = rebalanceGovernments;
        uiContext.asyncContext.runAsync([hoi4Gen, rebalance]() {
          hoi4Gen->rebuildFactions(rebalance);
          return true;
        });
      }
    }
    if (!hoi4Gen->hasStateEconomyData()) {
      ImGui::Text("Generate state data first");
    }
    {
      showCountryGenerationControls(cfg);
      ImGui::SameLine();
      if (countryDetailsPending()) {
        ImGui::PushStyleColor(ImGuiCol_Button,
                              ImVec4(1.0f, 0.2f, 0.2f, 1.0f)); // Red
      }

      {
        Fwg::UI::PrerequisiteGuard actionGuard{
            Rpx::Hoi4::PrerequisiteChecker::canGenerateCountryDetails(
                *hoi4Gen)};
        if (ImGui::Button("Recalculate country details")) {
          uiContext.asyncContext.runAsync([hoi4Gen]() {
            // generate only country details, no new countries

            // Recalculate without replacing political choices.
            hoi4Gen->recalculateCountryDetails();
            return true;
          });
        }
      }
      {
        Fwg::UI::PrerequisiteGuard actionGuard{
            Rpx::Hoi4::PrerequisiteChecker::canRecalculateMilitary(*hoi4Gen)};
        if (ImGui::Button("Recalculate country tech and forces")) {
          uiContext.asyncContext.runAsync([hoi4Gen]() {
            hoi4Gen->recalculateCountryMilitaryData();
            return true;
          });
        }
        ImGui::SameLine();
        if (ImGui::Button("Regenerate country forces")) {
          uiContext.asyncContext.runAsync([hoi4Gen]() {
            hoi4Gen->regenerateCountryForces();
            return true;
          });
        }
      }
      if (countryDetailsPending()) {
        ImGui::PopStyleColor();
      }
      {
        Fwg::UI::PrerequisiteGuard actionGuard{
            Rpx::Hoi4::PrerequisiteChecker::canGeneratePolitics(*hoi4Gen)};
        if (ImGui::Button("Generate country political data")) {
          uiContext.asyncContext.runAsync([hoi4Gen]() {
            // Explicitly replace political fields; factions remain
            // unchanged.
            hoi4Gen->regenerateCountryPolitics();
            return true;
          });
        }
      }
    }
  }
}
