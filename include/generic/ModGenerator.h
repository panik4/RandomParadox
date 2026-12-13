#pragma once
#include "ArdaGen.h"
#include "generic/StrategicRegion.h"
#include "io/GameDataImporter.h"
#include "namegeneration/NameGenerator.h"
#include "rendering/Images.h"
#include <map>
namespace Rpx {

class ModGenerator : public Arda::ArdaGen {

public:
  // vars - used for every game
  GameType gameType = GameType::Generic;
  int exportWidth = 16384;
  int exportHeight = 8192;
  Utils::Pathcfg pathcfg;
  // constructors&destructor
  ModGenerator(const std::string &configSubFolder, const GameType &gameType,
               const std::string &gameSubpath);
  ~ModGenerator();
  virtual bool createPaths() = 0;

  virtual void configureModGen(const std::string &configSubFolder,
                               const std::string &username,
                               const boost::property_tree::ptree &rpdConf) = 0;

  // initialize countries
  virtual void mapCountries();

  // Returns normally only after generation and export succeed; throws on
  // failure.
  virtual void generate() = 0;
  bool generateRemaining() override;
  virtual void initImageExporter() = 0;
  virtual void writeTextFiles(bool scenarioDetails) = 0;
  virtual void writeImages() = 0;

  void save(const std::string &path, const Fwg::Cfg &config) override;
  void load(const std::string &path, Fwg::Cfg &config) override;

}; // namespace Rpx
} // namespace Rpx
