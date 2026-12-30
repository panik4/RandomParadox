#include "hoi4/Hoi4ImageExporter.h"
namespace Rpx::Gfx::Hoi4 {
using namespace Arda::Gfx::Textures;
using namespace Fwg;
using namespace Fwg::Gfx;

ImageExporter::ImageExporter() {}

ImageExporter::ImageExporter(const std::string &gamePath,
                             const std::string &gameTag)
    : Rpx::Gfx::ImageExporter(gamePath, gameTag) {
  auto &conf = Cfg::Values();
  std::string mapFolderName = "/map/";
  std::string terrainsourceString = (gamePath + mapFolderName + "terrain.bmp");
  Image terrain = Fwg::IO::Reader::readGenericImage(
      terrainsourceString, conf.imageReadContext(), false);
  colourTables["terrain" + gameTag] = terrain.colourtable;

  std::string citySource = (gamePath + mapFolderName + "cities.bmp");
  Image cities = Fwg::IO::Reader::readGenericImage(
      citySource, conf.imageReadContext(), false);
  colourTables["cities" + gameTag] = cities.colourtable;

  std::string riverSource = (gamePath + mapFolderName + "rivers.bmp");
  Image rivers = Fwg::IO::Reader::readGenericImage(
      riverSource, conf.imageReadContext(), false);
  colourTables["rivers" + gameTag] = rivers.colourtable;

  std::string treeSource = (gamePath + mapFolderName + "trees.bmp");
  auto cut = conf.imageImportConfig.cut;
  conf.imageImportConfig.cut = false;
  Image trees = Fwg::IO::Reader::readGenericImage(
      treeSource, conf.imageReadContext(), false);
  conf.imageImportConfig.cut = cut;
  colourTables["trees" + gameTag] = trees.colourtable;

  std::string heightmapSource = (gamePath + mapFolderName + "heightmap.bmp");
  Image heightmap = Fwg::IO::Reader::readGenericImage(
      heightmapSource, conf.imageReadContext(), false);
  colourTables["heightmap" + gameTag] = heightmap.colourtable;
}

ImageExporter::~ImageExporter() {}

void ImageExporter::dump8BitCities(
    const Image &climateIn,
    const std::vector<std::shared_ptr<Arda::ArdaProvince>> &provinces,
    const std::string &path, const std::string &colourMapKey,
    const bool cut) const {
  Utils::Logging::logLine("ImageExporter::Writing cities to ",
                          Fwg::Utils::userFilter(path, Cfg::Values().username));
  Image cities(Cfg::Values().width, Cfg::Values().height, 8);
  cities.colourtable = colourTables.at(colourMapKey + gameTag);
  for (int i = 0; i < Cfg::Values().processingArea; i++)
    cities.setColourAtIndex(
        i,
        cities.lookUp(
            climateIn[i] ==
                    Cfg::Values()
                        .climateConfig
                        .climateClass(
                            static_cast<Fwg::Climate::Detail::ClimateClassId>(
                                16))
                        .primaryColour
                ? 15
                : 1));
  constexpr int paletteIndices[] = {15, 0, 1, 2};
  const auto waterColour =
      Cfg::Values()
          .climateConfig
          .climateClass(Fwg::Climate::Detail::ClimateClassId::WATER)
          .primaryColour;
  for (const auto &province : provinces) {
    if (!province || province->isSea() || province->isLake())
      continue;
    std::shared_ptr<Arda::Culture> dominant;
    double largestShare = 0.0;
    for (const auto &[culture, share] : province->cultures) {
      if (culture && share > largestShare) {
        dominant = culture;
        largestShare = share;
      }
    }
    if (!dominant)
      continue;
    if (dominant->cityStyle < 0 || dominant->cityStyle >= 4)
      throw std::invalid_argument("Invalid culture city style");
    const auto colour = cities.lookUp(paletteIndices[dominant->cityStyle]);
    for (const int pixel : province->pixels)
      if (climateIn[pixel] != waterColour)
        cities.setColourAtIndex(pixel, colour);
  }
  Bmp::save8bit(cities, path);
}

} // namespace Rpx::Gfx::Hoi4
