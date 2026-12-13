#pragma once
#include "ArdaUI/ArdaUI.h"
#include "MapEditorState.h"
#include "generic/ModGenerator.h"
#include <boost/property_tree/ptree.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace Rpx::UI {
class MapEditorModule;
}
namespace Rpx::Vic3 {
class Generator;
}
// Short alias for this namespace
namespace pt = boost::property_tree;
struct GameConfig {
  GameType type;
  std::string gameName;
  std::string gameShortName;
};

using Vic3Gen = Rpx::Vic3::Generator;

class GUI : public Arda::ArdaUI {
  // Lifecycle and application controls
  void onCivilisationUpdated() override;
  int showModuleGeneric();
  std::vector<GameConfig> gameConfigs;
  pt::ptree rpdConf;
  std::string configSubFolder;
  std::string username;
  std::shared_ptr<Rpx::ModGenerator> activeGenerator;
  bool pathsInitialized = false;
  bool validatedPaths = false;

  Rpx::UI::MapEditorState mapEditorState;
  // Configuration
  void initGameConfigs();
  std::shared_ptr<Rpx::ModGenerator> createGenerator(GameType gameType) const;
  const GameConfig &gameConfig(GameType gameType) const;
  const GameConfig &activeGameConfig() const;
  void selectGame(GameType gameType);
  bool validatePaths();
  template <class T> std::shared_ptr<T> getGeneratorPointer() {
    auto generator = std::dynamic_pointer_cast<T>(activeGenerator);
    if (!generator)
      throw std::logic_error("Active generator type does not match the "
                             "requested game-specific operation");
    return generator;
  }
  int showConfigure(Fwg::Cfg &cfg);
  int showRpdxConfigure();
  // Map editor
  void processMapEditorSelection();
  std::shared_ptr<Arda::ArdaRegion> getSelectedMapEditorState() const;
  std::shared_ptr<Arda::ArdaProvince> getSelectedMapEditorProvince() const;
  std::shared_ptr<Fwg::Civilization::Location>
  getSelectedMapEditorLocation() const;
  std::shared_ptr<Arda::ArdaContinent> getSelectedMapEditorContinent() const;
  std::shared_ptr<Arda::Country> getSelectedMapEditorCountry(
      const std::shared_ptr<Arda::ArdaRegion> &state) const;
  const Rpx::UI::MapEditorModule *getMapEditorModule();
  void showGenericCountryEditor(const std::shared_ptr<Arda::Country> &country);
  void showGenericStateEditor(const std::shared_ptr<Arda::ArdaRegion> &state);
  void showGenericAreaNameEditor(const std::shared_ptr<Fwg::Areas::Area> &area,
                                 const char *label);
  void showGenericContinentSummary(
      const std::shared_ptr<Arda::ArdaContinent> &continent,
      Fwg::UI::Elements::GridLayout &grid);
  void applyCountryBorderPaint(const std::shared_ptr<Arda::ArdaRegion> &state);
  void refreshMapEditorVisualization();
  void showMapEditorLayer();
  void countryEdit();
  void stateEdit();
  void countryDrag();

  void showCountryEditorControls() override;
  void showCountryEditorContents() override;
  void onCountryTabActivated() override;
  void onCountryImportCompleted() override;
  // Game tabs
  void showCountryGameActions(Fwg::Cfg &cfg) override;
  bool countryDetailsPending() const;
  int showHoi4Finalise();
  int showVic3Configure(std::shared_ptr<Vic3Gen> generator);
  void showSplineTab();
  int showVic3Finalise();
  void showEu5Finalise();

protected:
  Rpx::ModGenerator &currentGenerator() override;
  std::string windowTitle() const override;
  std::string frameTitle() const override;
  void onWindowReady() override;
  void renderTopBar() override;
  void renderSettingsTabs(Fwg::Cfg &cfg) override;
  void renderGenericContents(Fwg::Cfg &cfg) override;

public:
  GUI();
  void gameSpecificTabs(Fwg::Cfg &cfg);
  int shiny(const pt::ptree &rpdConf, const std::string &configSubFolder,
            const std::string &username);
};
