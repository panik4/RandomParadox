#include "UI/GUI.h"
#include "stb_image.h"

static bool showErrorPopup = false;
static std::string errorLog;

GUI::GUI() : Arda::ArdaUI() {}

void GUI::onCivilisationUpdated() {
  Arda::ArdaUI::onCivilisationUpdated();
  if (!activeGenerator)
    return;
  mapEditorState.selectedCountryTag.clear();
  uiContext.imageContext.resetTexture();
}

void GUI::renderGenericContents(Fwg::Cfg &cfg) {
  if (!validatedPaths)
    ImGui::BeginDisabled();
  Fwg::UI::FwgUI::renderGenericContents(cfg);
  if (!validatedPaths)
    ImGui::EndDisabled();
  ImGui::SameLine();
  showModuleGeneric();
}

void GUI::gameSpecificTabs(Fwg::Cfg &cfg) {
  const bool disabled = activeGenerator->gameType != GameType::Hoi4 &&
                        !activeGenerator->hasCivilisationData();
  if (disabled) {
    ImGui::BeginDisabled();
  }
  switch (activeGenerator->gameType) {
  case GameType::Hoi4:
    showStrategicRegionTab(cfg);
    showCountryTab(cfg);
    showHoi4Finalise();
    break;
  case GameType::Vic3:
    showStrategicRegionTab(cfg);
    showCountryTab(cfg);
    showNavmeshTab();
    showVic3Finalise();
    break;
  case GameType::Generic:
  case GameType::Eu4:
  case GameType::Eu5:
    break;
  }
  if (disabled) {
    ImGui::EndDisabled();
  }
}

namespace {
bool setWindowIcon(GLFWwindow *window, const std::string &path) {
  int width, height, channels;
  unsigned char *pixels =
      stbi_load(path.c_str(), &width, &height, &channels, 4);
  if (!pixels) {
    return false;
  }

  GLFWimage icon;
  icon.width = width;
  icon.height = height;
  icon.pixels = pixels;

  glfwSetWindowIcon(window, 1, &icon);

  stbi_image_free(pixels);
  return true;
}

} // namespace

Rpx::ModGenerator &GUI::currentGenerator() { return *activeGenerator; }

std::string GUI::windowTitle() const { return "RandomParadox 0.11.1"; }
std::string GUI::frameTitle() const { return "RandomParadox"; }

void GUI::onWindowReady() {
  setWindowIcon(window,
                Fwg::Cfg::Values().workingDirectory + "resources/worldMap.png");
}

void GUI::renderTopBar() {
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  const ImVec2 buttonSize(50, 30);
  const ImVec2 windowSize = ImGui::GetWindowSize();
  ImGui::SetCursorPos(ImVec2(windowSize.x - buttonSize.x - 10, 20));
  if (ImGui::Button("Exit", buttonSize))
    glfwSetWindowShouldClose(window, true);
  ImGui::PopStyleVar();

  if (!validatedPaths) {
    ImGui::TextColored({255, 0, 100, 255},
                       "You need to validate paths successfully before "
                       "being able to do anything else");
  }

  if (ImGui::BeginPopupModal("Error Log", nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::TextWrapped("%s", errorLog.c_str());
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    if (ImGui::Button("Close", ImVec2(120, 0))) {
      ImGui::CloseCurrentPopup();
      showErrorPopup = false;
    }
    ImGui::EndPopup();
  }
}

void GUI::renderSettingsTabs(Fwg::Cfg &cfg) {
  uiContext.layoutContext.leftColumnWidth = 0.4f;
  showConfigure(cfg);
  if (!validatedPaths)
    ImGui::BeginDisabled();
  defaultTabs(cfg, *activeGenerator);
  showCivilizationTab(cfg);
  gameSpecificTabs(cfg);
  overview(cfg);
  if (!validatedPaths)
    ImGui::EndDisabled();
}

int GUI::shiny(const pt::ptree &rpdConfRef,
               const std::string &configSubFolderRef,
               const std::string &usernameRef) {
  try {
    // rpx related
    this->rpdConf = rpdConfRef;
    this->configSubFolder = configSubFolderRef;
    this->username = usernameRef;
    initGameConfigs();
    activeGenerator = createGenerator(GameType::Hoi4);
    Fwg::Cfg::Values().climateConfig.addSecondaryColours(Fwg::Parsing::getLines(
        Fwg::Cfg::Values().resourcePath + "hoi4/colourMappings.txt"));
    return runApplication();
  } catch (std::exception &e) {
    Fwg::Utils::Logging::logLine("Error in GUI startup: ", e.what());
    return -1;
  }
}

int GUI::showModuleGeneric() {
  if (!validatedPaths)
    ImGui::BeginDisabled();
  if (activeGenerator->terrainData.detailedHeightMap.size() &&
      activeGenerator->hasClimateImageData(Fwg::Cfg::Values()) &&
      activeGenerator->provinceMap.initialised() &&
      activeGenerator->regionMap.initialised()) {
    if (ImGui::Button(
            std::string("Generate " + activeGameConfig().gameName + " mod")
                .c_str())) {

      auto generator = activeGenerator;
      uiContext.asyncContext.runAsync(
          [generator]() {
            generator->generate();
            return true;
          },
          [this](Fwg::UI::TaskResult::Outcome) { onCivilisationUpdated(); });
    }
  }
  ImGui::SameLine();
  if (ImGui::Button(std::string("Generate world + " +
                                activeGameConfig().gameName + " mod in one go")
                        .c_str())) {
    auto generator = activeGenerator;
    generationPreviewActive = uiContext.asyncContext.runAsync(
        [generator]() {
          if (!generator->generateWorld())
            return false;
          generator->generate();
          return true;
        },
        [this](Fwg::UI::TaskResult::Outcome) { onCivilisationUpdated(); });
  }
  if (!validatedPaths)
    ImGui::EndDisabled();
  return 0;
}
