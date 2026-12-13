#include "UI/GUI.h"
#include "UI/Hoi4UI.h"
#include "eu4/Eu4Generator.h"
#include "eu5/Eu5Generator.h"
#include "misc/cpp/imgui_stdlib.h"
#include "vic3/Vic3Generator.h"
#include <algorithm>
#include <iterator>

// hardcoded init of some game configs
void GUI::initGameConfigs() {
  gameConfigs = {{GameType::Hoi4, "Hearts of Iron IV", "hoi4"},
                 {GameType::Vic3, "Victoria 3", "vic3"},
                 {GameType::Eu4, "Europa Universalis IV", "eu4"},
                 {GameType::Eu5, "Europa Universalis V", "eu5"}};
}

std::shared_ptr<Rpx::ModGenerator>
GUI::createGenerator(GameType gameType) const {
  switch (gameType) {
  case GameType::Hoi4:
    return std::make_shared<Rpx::Hoi4::Generator>(configSubFolder, rpdConf);
  case GameType::Vic3:
    return std::make_shared<Rpx::Vic3::Generator>(configSubFolder, rpdConf);
  case GameType::Eu4:
    return std::make_shared<Rpx::Eu4::Generator>(configSubFolder, rpdConf);
  case GameType::Eu5:
    return std::make_shared<Rpx::Eu5::Generator>(configSubFolder, rpdConf);
  case GameType::Generic:
    break;
  }
  throw std::invalid_argument("Cannot create a generator for this game type");
}

const GameConfig &GUI::gameConfig(GameType gameType) const {
  const auto config = std::find_if(
      gameConfigs.begin(), gameConfigs.end(),
      [gameType](const GameConfig &entry) { return entry.type == gameType; });
  if (config == gameConfigs.end())
    throw std::logic_error("No display configuration exists for game type");
  return *config;
}

const GameConfig &GUI::activeGameConfig() const {
  if (!activeGenerator)
    throw std::logic_error("No active game generator");
  return gameConfig(activeGenerator->gameType);
}

void GUI::selectGame(GameType gameType) {
  auto replacement = createGenerator(gameType);
  activeGenerator = std::move(replacement);
  uiContext.imageContext.updateImage(0, Fwg::Gfx::Image{});
  uiContext.imageContext.updateImage(1, Fwg::Gfx::Image{});
  uiContext.imageContext.resetTexture();
  if (gameType == GameType::Hoi4) {
    Fwg::Cfg::Values().climateConfig.addSecondaryColours(Fwg::Parsing::getLines(
        Fwg::Cfg::Values().resourcePath + "hoi4/colourMappings.txt"));
  }
  resetMapSelection();
  const auto activeLayer = mapEditorState.activeLayer;
  mapEditorState = {};
  mapEditorState.activeLayer = activeLayer;
  resetStrategicRegionSelection();
  Rpx::Utils::autoLocateGameFolder(activeGenerator->pathcfg.gamePath,
                                   activeGameConfig().gameName,
                                   activeGenerator->pathcfg.gameSubPath);
  Rpx::Utils::autoLocateGameModFolder(activeGameConfig().gameName,
                                      activeGenerator->pathcfg);
  validatedPaths = false;
  validatePaths();
  activeGenerator->configure(Fwg::Cfg::Values());
}

bool GUI::validatePaths() {
  validatedPaths = Rpx::Utils::autoLocateGameFolder(
      activeGenerator->pathcfg.gamePath, activeGameConfig().gameName,
      activeGenerator->pathcfg.gameSubPath);
  if (validatedPaths)
    validatedPaths =
        Rpx::Utils::validateGameModFolder(activeGenerator->pathcfg);
  if (validatedPaths)
    validatedPaths = Rpx::Utils::validateModFolder(activeGenerator->pathcfg);
  if (!validatedPaths)
    return false;
  activeGenerator->initImageExporter();
  activeGenerator->ardaData.nData = Rpx::NameGeneration::prepare(
      Fwg::Cfg::Values().resourcePath + "names",
      activeGenerator->pathcfg.gamePath, activeGenerator->gameType);
  return validatedPaths;
}

int GUI::showConfigure(Fwg::Cfg &cfg) {

  if (Fwg::UI::Elements::BeginMainTabItem("Configure")) {
    uiContext.layoutContext.leftColumnWidth = 1.0f;
    uiContext.helpContext.showHelpTextBox("Configure");
    if (Fwg::UI::Elements::BeginSubTabBar("Config tabs", 0.0f)) {
      showRpdxConfigure();
      showFwgConfigure(cfg, currentGenerator());
      Fwg::UI::Elements::EndSubTabBar();
    }
    ImGui::EndTabItem();
  }
  return 0;
}

namespace {
// Helper function for path input with normalization
bool PathInput(const char *label, std::string &path, bool validate = true) {
  ImGui::InputText(label, &path);
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    Rpx::Utils::sanitizePath(path);
    return validate;
  }
  return false;
}

} // namespace

int GUI::showRpdxConfigure() {
  if (Fwg::UI::Elements::BeginSubTabItem("RandomParadox Configuration")) {
    uiContext.tabSwitchEvent();

    if (!pathsInitialized && !uiContext.asyncContext.busy()) {
      pathsInitialized = true;
      Rpx::Utils::autoLocateGameFolder(activeGenerator->pathcfg.gamePath,
                                       activeGameConfig().gameName,
                                       activeGenerator->pathcfg.gameSubPath);
      Rpx::Utils::autoLocateGameModFolder(activeGameConfig().gameName,
                                          activeGenerator->pathcfg);
      validatePaths();
    }

    ImGui::SeparatorText("Game and Configuration Selection");

    // Prepare data for grid layout
    std::vector<const char *> gameSelection;
    for (auto &gameConfig : gameConfigs) {
      gameSelection.push_back(gameConfig.gameName.c_str());
    }

    // Game selection
    {
      const auto selected = std::find_if(
          gameConfigs.begin(), gameConfigs.end(), [this](const GameConfig &c) {
            return c.type == activeGenerator->gameType;
          });
      int selectedGame =
          static_cast<int>(std::distance(gameConfigs.begin(), selected));
      Fwg::UI::Elements::GridLayout grid(3, scaled(120.0f), scaled(12.0f));

      // Game Selection
      if (grid.AddListBox("Select Game", &selectedGame, gameSelection.data(),
                          static_cast<int>(gameSelection.size()), 4, 350.0f)) {
        selectGame(gameConfigs.at(selectedGame).type);
      }
    }

    ImGui::Spacing();
    ImGui::SeparatorText("Path Configuration");

    // Path inputs with automatic normalization
    bool needsValidation = false;
    ImGui::PushItemWidth(scaled(600.0f));
    ImGui::InputText("Mod Name", &activeGenerator->pathcfg.modName);
    needsValidation |= ImGui::IsItemDeactivatedAfterEdit();
    needsValidation |=
        PathInput("Game Path", activeGenerator->pathcfg.gamePath);
    needsValidation |=
        PathInput("Mods Directory", activeGenerator->pathcfg.gameModsDirectory);
    needsValidation |=
        PathInput("Mod Path", activeGenerator->pathcfg.gameModPath);
    ImGui::PopItemWidth();

    if (needsValidation) {
      validatePaths();
    }

    ImGui::Spacing();

    if (Fwg::UI::Elements::Button("Find Game Files", false, ImVec2(180, 0))) {
      Rpx::Utils::autoLocateGameFolder(activeGenerator->pathcfg.gamePath,
                                       activeGameConfig().gameName,
                                       activeGenerator->pathcfg.gameSubPath);
    }
    ImGui::SameLine();
    if (Fwg::UI::Elements::Button("Find Mods Folder", false, ImVec2(180, 0))) {
      Rpx::Utils::autoLocateGameModFolder(activeGameConfig().gameName,
                                          activeGenerator->pathcfg);
    }
    ImGui::SameLine();
    if (Fwg::UI::Elements::ImportantStepButton("Validate Paths",
                                               ImVec2(180, 0))) {
      validatePaths();
    }

    ImGui::Spacing();
    ImGui::SeparatorText("World Configuration");

    {
      Fwg::UI::Elements::GridLayout grid(2, scaled(250.0f), scaled(12.0f));

      if (grid.AddInputDouble(
              "Population Factor",
              &activeGenerator->ardaConfig.worldPopulationFactor, 0.0, 10.0)) {
        activeGenerator->ardaConfig.calculateTargetWorldPopulation();
      }
      grid.AddText("Target Population", "%.1f Mio",
                   currentGenerator().ardaConfig.targetWorldPopulation /
                       1000'000.0);

      if (grid.AddInputDouble("Industry Factor",
                              &activeGenerator->ardaConfig.worldIndustryFactor,
                              0.0, 10.0)) {
        activeGenerator->ardaConfig.calculateTargetWorldGdp();
        if (auto generator =
                std::dynamic_pointer_cast<Hoi4Gen>(activeGenerator))
          generator->onIndustryConfigurationChanged();
      }
      grid.AddText("Target GDP", "%.2f Trillion",
                   currentGenerator().ardaConfig.targetWorldGdp /
                       1000'000'000'000.0);
    }

    ImGui::Spacing();

    if (activeGenerator->gameType == GameType::Hoi4) {
      auto hoi4Gen = getGeneratorPointer<Hoi4Gen>();
      Rpx::UI::Hoi4::showHoi4Configure(hoi4Gen);
    } else if (activeGenerator->gameType == GameType::Vic3) {
      auto vic3Gen = getGeneratorPointer<Vic3Gen>();
      showVic3Configure(vic3Gen);
    }

    ImGui::EndTabItem();
  }

  return 0;
}
