#include "civilisation/Topography.h"
#include "climate/ClimateWeights.h"
#include "hoi4/Hoi4Heightmap.h"
#include "hoi4/Hoi4WaterColour.h"
#include "io/ImageExporter.h"
namespace Rpx::Gfx {
using namespace Fwg;
using namespace Fwg::Gfx;

const std::map<std::string, std::map<Gfx::Colour, int>>
    ImageExporter::colourMaps{
        {"terrainHoi4",
         {{Cfg::Values().colours["rockyHills"], 2},
          {Cfg::Values().colours["snowyHills"], 16},
          {Cfg::Values().colours["rockyMountains"], 6},
          {Cfg::Values().colours["snowyMountains"], 16},
          {Cfg::Values().colours["rockyPeaks"], 11},
          {Cfg::Values().colours["snowyPeaks"], 16},
          {Cfg::Values().colours["grassland"], 0},
          {Cfg::Values().colours["grasslandHills"], 17},
          {Cfg::Values().colours["grasslandMountains"], 20},
          {Cfg::Values().colours["desert"], 3},
          {Cfg::Values().colours["desertHills"], 8},
          {Cfg::Values().colours["desertMountains"], 10},
          {Cfg::Values().colours["forest"], 4},
          {Cfg::Values().colours["forestHills"], 1},
          {Cfg::Values().colours["forestMountains"], 4},
          {Cfg::Values().colours["savanna"], 0},
          {Cfg::Values().colours["drysavanna"], 12},
          {Cfg::Values().colours["jungle"], 21},
          {Cfg::Values().colours["tundra"], 19},
          {Cfg::Values().colours["ice"], 2},
          {Cfg::Values().colours["marsh"], 9},
          {Cfg::Values().colours["urban"], 13},
          {Cfg::Values().colours["farm"], 5},
          {Cfg::Values().colours["sea"], 15}}},
        {"riversHoi4",
         {{Cfg::Values().colours["land"], 255},
          {Cfg::Values().colours["river"], 3},
          {Cfg::Values().colours["river"] * 0.9, 3},
          {Cfg::Values().colours["river"] * 0.8, 6},
          {Cfg::Values().colours["river"] * 0.7, 6},
          {Cfg::Values().colours["river"] * 0.6, 10},
          {Cfg::Values().colours["river"] * 0.5, 11},
          {Cfg::Values().colours["river"] * 0.3, 11},
          {Cfg::Values().colours["river"] * 0.2, 11},
          {Cfg::Values().colours["river"] * 0.1, 11},
          {Cfg::Values().colours["sea"], 254},
          {Cfg::Values().colours["riverStart"], 0},
          {Cfg::Values().colours["riverStartTributary"], 3},
          {Cfg::Values().colours["riverEnd"], 1}}},
        {"treesHoi4",
         {{Cfg::Values().colours["rockyHills"], 5},
          {Cfg::Values().colours["snowyHills"], 5},
          {Cfg::Values().colours["rockyMountains"], 5},
          {Cfg::Values().colours["snowyMountains"], 5},
          {Cfg::Values().colours["rockyPeaks"], 5},
          {Cfg::Values().colours["snowyPeaks"], 5},
          {Cfg::Values().colours["grassland"], 5},
          {Cfg::Values().colours["grasslandHills"], 6},
          {Cfg::Values().colours["grasslandMountains"], 6},
          {Cfg::Values().colours["desert"], 2},
          {Cfg::Values().colours["desertHills"], 2},
          {Cfg::Values().colours["desertMountains"], 2},
          {Cfg::Values().colours["forest"], 6},
          {Cfg::Values().colours["forestHills"], 6},
          {Cfg::Values().colours["forestMountains"], 6},
          {Cfg::Values().colours["savanna"], 3},
          {Cfg::Values().colours["drysavanna"], 2},
          {Cfg::Values().colours["jungle"], 28},
          {Cfg::Values().colours["tundra"], 5},
          {Cfg::Values().colours["ice"], 5},
          {Cfg::Values().colours["marsh"], 5},
          {Cfg::Values().colours["urban"], 5},
          {Cfg::Values().colours["farm"], 5},
          {Cfg::Values().colours["empty"], 0},
          {Cfg::Values().colours["sea"], 0}}},
        {"riversEu4",
         {{Cfg::Values().colours["land"], 255},
          {Cfg::Values().colours["river"], 3},
          {Cfg::Values().colours["river"] * 0.9, 3},
          {Cfg::Values().colours["river"] * 0.8, 5},
          {Cfg::Values().colours["river"] * 0.7, 7},
          {Cfg::Values().colours["river"] * 0.6, 9},
          {Cfg::Values().colours["river"] * 0.5, 10},
          {Cfg::Values().colours["river"] * 0.4, 11},
          {Cfg::Values().colours["sea"], 254},
          {Cfg::Values().colours["riverStart"], 0},
          {Cfg::Values().colours["riverStartTributary"], 3},
          {Cfg::Values().colours["riverEnd"], 1}}},
        {"treesEu4",
         {{Cfg::Values().colours["rockyHills"], 0},
          {Cfg::Values().colours["snowyHills"], 0},
          {Cfg::Values().colours["rockyMountains"], 0},
          {Cfg::Values().colours["snowyMountains"], 0},
          {Cfg::Values().colours["rockyPeaks"], 0},
          {Cfg::Values().colours["snowyPeaks"], 0},
          {Cfg::Values().colours["grassland"], 0},
          {Cfg::Values().colours["grasslandHills"], 0},
          {Cfg::Values().colours["grasslandMountains"], 0},
          {Cfg::Values().colours["desert"], 0},
          {Cfg::Values().colours["desertHills"], 0},
          {Cfg::Values().colours["desertMountains"], 0},
          {Cfg::Values().colours["forest"], 6},
          {Cfg::Values().colours["forestHills"], 6},
          {Cfg::Values().colours["forestMountains"], 6},
          {Cfg::Values().colours["savanna"], 0},
          {Cfg::Values().colours["drysavanna"], 0},
          {Cfg::Values().colours["jungle"], 28},
          {Cfg::Values().colours["tundra"], 0},
          {Cfg::Values().colours["ice"], 0},
          {Cfg::Values().colours["marsh"], 0},
          {Cfg::Values().colours["urban"], 0},
          {Cfg::Values().colours["farm"], 0},
          {Cfg::Values().colours["empty"], 0},
          {Cfg::Values().colours["sea"], 0}}},
        {"terrainEu4",
         {{Cfg::Values().colours["rockyHills"], 1},
          {Cfg::Values().colours["snowyHills"], 16},
          {Cfg::Values().colours["rockyMountains"], 6},
          {Cfg::Values().colours["snowyMountains"], 16},
          {Cfg::Values().colours["rockyPeaks"], 6},
          {Cfg::Values().colours["snowyPeaks"], 16},
          {Cfg::Values().colours["grassland"], 0},
          {Cfg::Values().colours["grasslandHills"], 0},
          {Cfg::Values().colours["grasslandMountains"], 0},
          {Cfg::Values().colours["desert"], 4},
          {Cfg::Values().colours["desertHills"], 4},
          {Cfg::Values().colours["desertMountains"], 4},
          {Cfg::Values().colours["forest"], 1},
          {Cfg::Values().colours["forestHills"], 1},
          {Cfg::Values().colours["forestMountains"], 1},
          {Cfg::Values().colours["savanna"], 0},
          {Cfg::Values().colours["drysavanna"], 0},
          {Cfg::Values().colours["jungle"], 28},
          {Cfg::Values().colours["tundra"], 0},
          {Cfg::Values().colours["ice"], 16},
          {Cfg::Values().colours["marsh"], 0},
          {Cfg::Values().colours["urban"], 0},
          {Cfg::Values().colours["farm"], 0},
          {Cfg::Values().colours["sea"], 15}}}

    };
using namespace Fwg::Climate::Detail;
const std::map<std::string, std::map<int, int>> ImageExporter::indexMaps{
    {"terrainHoi4",
     {{(int)ClimateClassId::TROPICSRAINFOREST, 21},
      {100 + (int)ClimateClassId::TROPICSRAINFOREST, 22},
      {200 + (int)ClimateClassId::TROPICSRAINFOREST, 27},
      {300 + (int)ClimateClassId::TROPICSRAINFOREST, 27},
      {(int)ClimateClassId::TROPICSMONSOON, 22},
      {100 + (int)ClimateClassId::TROPICSMONSOON, 22},
      {200 + (int)ClimateClassId::TROPICSMONSOON, 27},
      {300 + (int)ClimateClassId::TROPICSMONSOON, 27},
      {(int)ClimateClassId::TROPICSSAVANNA, 5},
      {100 + (int)ClimateClassId::TROPICSSAVANNA, 18},
      {200 + (int)ClimateClassId::TROPICSSAVANNA, 18},
      {300 + (int)ClimateClassId::TROPICSSAVANNA, 27},
      {(int)ClimateClassId::DESERT, 7},
      {100 + (int)ClimateClassId::DESERT, 10},
      {200 + (int)ClimateClassId::DESERT, 8},
      {300 + (int)ClimateClassId::DESERT, 31},
      {(int)ClimateClassId::COLDDESERT, 3},
      {100 + (int)ClimateClassId::COLDDESERT, 10},
      {200 + (int)ClimateClassId::COLDDESERT, 8},
      {300 + (int)ClimateClassId::COLDDESERT, 16},
      {(int)ClimateClassId::HOTSEMIARID, 0},
      {100 + (int)ClimateClassId::HOTSEMIARID, 20},
      {200 + (int)ClimateClassId::HOTSEMIARID, 19},
      {300 + (int)ClimateClassId::HOTSEMIARID, 11},
      {(int)ClimateClassId::COLDSEMIARID, 0},
      {100 + (int)ClimateClassId::COLDSEMIARID, 18},
      {200 + (int)ClimateClassId::COLDSEMIARID, 19},
      {300 + (int)ClimateClassId::COLDSEMIARID, 16},
      {(int)ClimateClassId::TEMPERATEHOT, 0},
      {100 + (int)ClimateClassId::TEMPERATEHOT, 2},
      {200 + (int)ClimateClassId::TEMPERATEHOT, 20},
      {300 + (int)ClimateClassId::TEMPERATEHOT, 16},
      {(int)ClimateClassId::TEMPERATEWARM, 4},
      {100 + (int)ClimateClassId::TEMPERATEWARM, 2},
      {200 + (int)ClimateClassId::TEMPERATEWARM, 20},
      {300 + (int)ClimateClassId::TEMPERATEWARM, 16},
      {(int)ClimateClassId::TEMPERATECOLD, 17},
      {100 + (int)ClimateClassId::TEMPERATECOLD, 2},
      {200 + (int)ClimateClassId::TEMPERATECOLD, 16},
      {300 + (int)ClimateClassId::TEMPERATECOLD, 16},
      {(int)ClimateClassId::CONTINENTALHOT, 1},
      {100 + (int)ClimateClassId::CONTINENTALHOT, 2},
      {200 + (int)ClimateClassId::CONTINENTALHOT, 20},
      {300 + (int)ClimateClassId::CONTINENTALHOT, 16},
      {(int)ClimateClassId::CONTINENTALWARM, 4},
      {100 + (int)ClimateClassId::CONTINENTALWARM, 20},
      {200 + (int)ClimateClassId::CONTINENTALWARM, 11},
      {300 + (int)ClimateClassId::CONTINENTALWARM, 16},
      {(int)ClimateClassId::CONTINENTALCOLD, 1},
      {100 + (int)ClimateClassId::CONTINENTALCOLD, 2},
      {200 + (int)ClimateClassId::CONTINENTALCOLD, 16},
      {300 + (int)ClimateClassId::CONTINENTALCOLD, 16},
      {(int)ClimateClassId::POLARTUNDRA, 9},
      {100 + (int)ClimateClassId::POLARTUNDRA, 12},
      {200 + (int)ClimateClassId::POLARTUNDRA, 16},
      {300 + (int)ClimateClassId::POLARTUNDRA, 16},
      {(int)ClimateClassId::POLARARCTIC, 16},
      {100 + (int)ClimateClassId::POLARARCTIC, 16},
      {200 + (int)ClimateClassId::POLARARCTIC, 16},
      {300 + (int)ClimateClassId::POLARARCTIC, 16},
      {(int)ClimateClassId::SNOW, 16},
      {100 + (int)ClimateClassId::SNOW, 16},
      {200 + (int)ClimateClassId::SNOW, 16},
      {300 + (int)ClimateClassId::SNOW, 16},
      {(int)ClimateClassId::WATER, 15},
      {100 + (int)ClimateClassId::WATER, 15},
      {200 + (int)ClimateClassId::WATER, 15},
      {300 + (int)ClimateClassId::WATER, 15}

     }},
    {"treeterrainHoi4",
     {{(int)ForestType::NONE, 0},
      {(int)ForestType::BOREAL, 1},
      {(int)ForestType::TEMPERATENEEDLE, 1},
      {(int)ForestType::TEMPERATEMIXED, 4},
      {(int)ForestType::SPARSE, 4},
      {(int)ForestType::TROPICALDRY, 22},
      {(int)ForestType::TROPICALMOIST, 21}}},
    {"treesHoi4",
     {{(int)ForestType::NONE, 0},
      {(int)ForestType::BOREAL, 6},
      {(int)ForestType::TEMPERATENEEDLE, 6},
      {(int)ForestType::TEMPERATEMIXED, 5},
      {(int)ForestType::SPARSE, 3},
      {(int)ForestType::TROPICALDRY, 28},
      {(int)ForestType::TROPICALMOIST, 29}}},
    {"riversHoi4",
     {{(int)0, 0},
      {(int)1, 6},
      {(int)2, 6},
      {(int)ForestType::TEMPERATEMIXED, 5},
      {(int)ForestType::SPARSE, 3},
      {(int)ForestType::TROPICALDRY, 28},
      {(int)ForestType::TROPICALMOIST, 29}}},
    {"terrainEu4",
     {{(int)ClimateClassId::TROPICSRAINFOREST, 21},
      {100 + (int)ClimateClassId::TROPICSRAINFOREST, 22},
      {200 + (int)ClimateClassId::TROPICSRAINFOREST, 27},
      {300 + (int)ClimateClassId::TROPICSRAINFOREST, 27},
      {(int)ClimateClassId::TROPICSMONSOON, 22},
      {100 + (int)ClimateClassId::TROPICSMONSOON, 22},
      {200 + (int)ClimateClassId::TROPICSMONSOON, 27},
      {300 + (int)ClimateClassId::TROPICSMONSOON, 27},
      {(int)ClimateClassId::TROPICSSAVANNA, 5},
      {100 + (int)ClimateClassId::TROPICSSAVANNA, 18},
      {200 + (int)ClimateClassId::TROPICSSAVANNA, 18},
      {300 + (int)ClimateClassId::TROPICSSAVANNA, 27},
      {(int)ClimateClassId::DESERT, 7},
      {100 + (int)ClimateClassId::DESERT, 10},
      {200 + (int)ClimateClassId::DESERT, 8},
      {300 + (int)ClimateClassId::DESERT, 31},
      {(int)ClimateClassId::COLDDESERT, 3},
      {100 + (int)ClimateClassId::COLDDESERT, 10},
      {200 + (int)ClimateClassId::COLDDESERT, 8},
      {300 + (int)ClimateClassId::COLDDESERT, 16},
      {(int)ClimateClassId::HOTSEMIARID, 0},
      {100 + (int)ClimateClassId::HOTSEMIARID, 20},
      {200 + (int)ClimateClassId::HOTSEMIARID, 19},
      {300 + (int)ClimateClassId::HOTSEMIARID, 11},
      {(int)ClimateClassId::COLDSEMIARID, 0},
      {100 + (int)ClimateClassId::COLDSEMIARID, 18},
      {200 + (int)ClimateClassId::COLDSEMIARID, 19},
      {300 + (int)ClimateClassId::COLDSEMIARID, 16},
      {(int)ClimateClassId::TEMPERATEHOT, 0},
      {100 + (int)ClimateClassId::TEMPERATEHOT, 2},
      {200 + (int)ClimateClassId::TEMPERATEHOT, 20},
      {300 + (int)ClimateClassId::TEMPERATEHOT, 16},
      {(int)ClimateClassId::TEMPERATEWARM, 4},
      {100 + (int)ClimateClassId::TEMPERATEWARM, 2},
      {200 + (int)ClimateClassId::TEMPERATEWARM, 20},
      {300 + (int)ClimateClassId::TEMPERATEWARM, 16},
      {(int)ClimateClassId::TEMPERATECOLD, 17},
      {100 + (int)ClimateClassId::TEMPERATECOLD, 2},
      {200 + (int)ClimateClassId::TEMPERATECOLD, 16},
      {300 + (int)ClimateClassId::TEMPERATECOLD, 16},
      {(int)ClimateClassId::CONTINENTALHOT, 1},
      {100 + (int)ClimateClassId::CONTINENTALHOT, 2},
      {200 + (int)ClimateClassId::CONTINENTALHOT, 20},
      {300 + (int)ClimateClassId::CONTINENTALHOT, 16},
      {(int)ClimateClassId::CONTINENTALWARM, 4},
      {100 + (int)ClimateClassId::CONTINENTALWARM, 20},
      {200 + (int)ClimateClassId::CONTINENTALWARM, 11},
      {300 + (int)ClimateClassId::CONTINENTALWARM, 16},
      {(int)ClimateClassId::CONTINENTALCOLD, 1},
      {100 + (int)ClimateClassId::CONTINENTALCOLD, 2},
      {200 + (int)ClimateClassId::CONTINENTALCOLD, 16},
      {300 + (int)ClimateClassId::CONTINENTALCOLD, 16},
      {(int)ClimateClassId::POLARTUNDRA, 9},
      {100 + (int)ClimateClassId::POLARTUNDRA, 12},
      {200 + (int)ClimateClassId::POLARTUNDRA, 16},
      {300 + (int)ClimateClassId::POLARTUNDRA, 16},
      {(int)ClimateClassId::POLARARCTIC, 0},
      {100 + (int)ClimateClassId::POLARARCTIC, 16},
      {200 + (int)ClimateClassId::POLARARCTIC, 16},
      {300 + (int)ClimateClassId::POLARARCTIC, 16},
      {(int)ClimateClassId::SNOW, 16},
      {100 + (int)ClimateClassId::SNOW, 16},
      {200 + (int)ClimateClassId::SNOW, 16},
      {300 + (int)ClimateClassId::SNOW, 16},
      {(int)ClimateClassId::WATER, 15},
      {100 + (int)ClimateClassId::WATER, 15},
      {200 + (int)ClimateClassId::WATER, 15},
      {300 + (int)ClimateClassId::WATER, 15}

     }},
    {"treeterrainEu4",
     {{(int)ForestType::NONE, 0},
      {(int)ForestType::BOREAL, 1},
      {(int)ForestType::TEMPERATENEEDLE, 1},
      {(int)ForestType::TEMPERATEMIXED, 4},
      {(int)ForestType::SPARSE, 4},
      {(int)ForestType::TROPICALDRY, 22},
      {(int)ForestType::TROPICALMOIST, 21}}},
    {"treesEu4",
     {{(int)ForestType::NONE, 0},
      {(int)ForestType::BOREAL, 6},
      {(int)ForestType::TEMPERATENEEDLE, 6},
      {(int)ForestType::TEMPERATEMIXED, 5},
      {(int)ForestType::SPARSE, 3},
      {(int)ForestType::TROPICALDRY, 28},
      {(int)ForestType::TROPICALMOIST, 29}}},
    {"riversEu4",
     {{(int)0, 0},
      {(int)1, 6},
      {(int)2, 6},
      {(int)ForestType::TEMPERATEMIXED, 5},
      {(int)ForestType::SPARSE, 3},
      {(int)ForestType::TROPICALDRY, 28},
      {(int)ForestType::TROPICALMOIST, 29}}}

};

ImageExporter::ImageExporter() {}

ImageExporter::ImageExporter(const std::string &gamePath,
                             const std::string &gameTag)
    : gamePath{gamePath}, gameTag{gameTag} {}

ImageExporter::~ImageExporter() {}

void ImageExporter::writeBufferPixels(std::vector<unsigned char> &pixels,
                                      int index, const Fwg::Gfx::Colour &colour,
                                      unsigned char alphaValue) {
  pixels[index] = colour.getBlue();
  pixels[index + 1] = colour.getGreen();
  pixels[index + 2] = colour.getRed();
  pixels[index + 3] = alphaValue;
}

void ImageExporter::dump8BitHeightmap(const std::vector<float> &altitudeData,
                                      const std::string &path,
                                      const std::string &colourMapKey) const {
  Utils::Logging::logLine("ImageExporter::Copying heightmap to ",
                          Fwg::Utils::userFilter(path, Cfg::Values().username));
  auto &conf = Cfg::Values();
  auto heightMap = Fwg::Gfx::Image(conf.width, conf.height, 24, altitudeData);
  if (!heightMap.initialised()) {
    Utils::Logging::logLine("ImageExporter::Heightmap not yet initialised");
    return;
  }
  if (heightMap.size() != conf.processingArea) {
    Utils::Logging::logLine("ImageExporter::Heightmap size mismatch");
    return;
  }
  if (gameTag == "Vic3") {
    // need to scale to default vic3 map sizes, due to their compression
    int width = heightMap.width();
    int height = heightMap.height();
    //  save the bmp as a png
    auto h2 = Util::scale(heightMap, width * 2, height * 2, false);
    Png::save(h2, path + ".png", true, LCT_GREY, 16);
    heightMap = h2;
  } else {
    Image outputMap(Cfg::Values().width, Cfg::Values().height, 8);
    outputMap.colourtable = colourTables.at(colourMapKey + gameTag);
    const auto ceilings = gameTag == "Hoi4"
                              ? Rpx::Hoi4::coastalHeightCeilings(
                                    altitudeData, conf.width, conf.height,
                                    conf.terrainConfig.seaLevel)
                              : std::vector<unsigned char>{};
    for (int i = 0; i < Cfg::Values().processingArea; i++) {
      const auto value = ceilings.empty()
                             ? heightMap[i].getRed()
                             : std::min(heightMap[i].getRed(), ceilings[i]);
      outputMap.setColourAtIndex(i, outputMap.lookUp(value));
    }

    Bmp::save8bit(outputMap, path + ".bmp");
  }
}

void ImageExporter::dump8BitTerrain(
    const Fwg::Terrain::TerrainData &terrainData,
    const Fwg::Climate::ClimateData &climateIn,
    const Arda::Civilization::CivilizationLayer &civLayer,
    const std::string &path, const std::string &colourMapKey,
    const bool cut) const {
  const auto forestMask = Arda::Civilization::forestCoverageMask(
      civLayer, Fwg::Cfg::Values().processingArea);
  Utils::Logging::logLine("ImageExporter::Writing terrain to ",
                          Fwg::Utils::userFilter(path, Cfg::Values().username));
  auto &conf = Cfg::Values();
  if (climateIn.climateChances.size() != conf.processingArea ||
      climateIn.forestTypes.size() != conf.processingArea ||
      climateIn.forestDensity.size() != conf.processingArea ||
      terrainData.landFormIds.size() != conf.processingArea) {
    Utils::Logging::logLine("ImageExporter::Climate data size mismatch");
    // print all the sizes
    Utils::Logging::logLine("Climates size: ", climateIn.climateChances.size());
    Utils::Logging::logLine("TreeCoverage size: ",
                            climateIn.forestTypes.size());
    Utils::Logging::logLine("Canopy size: ", climateIn.forestDensity.size());
    Utils::Logging::logLine("Landforms size: ", terrainData.landFormIds.size());

    return;
  }

  Image hoi4terrain(conf.width, conf.height, 8);
  hoi4terrain.colourtable = colourTables.at(colourMapKey + gameTag);

  for (auto i = 0; i < conf.processingArea; i++) {
    int elevationMod = 0;
    const auto &landformId = terrainData.landFormIds.at(i);
    if (landformId == Terrain::LandformId::HILLS) {
      elevationMod = 100;
    } else if (landformId == Terrain::LandformId::MOUNTAINS) {
      elevationMod = 200;
    } else if (landformId == Terrain::LandformId::PEAKS) {
      elevationMod = 300;
    } else if (landformId == Terrain::LandformId::LOWHILLS) {
      elevationMod = 100;
    }

    const auto mappedTerrain = Fwg::Climate::weightedClimateCategory(
        climateIn.climateChances.getWeightedChances(i), [&](auto type) {
          return indexMaps.at(colourMapKey + gameTag)
              .at(elevationMod + static_cast<int>(type));
        });
    hoi4terrain.setColourAtIndex(i, hoi4terrain.lookUp(mappedTerrain));
    auto treeType = (int)climateIn.forestTypes[i];
    if (treeType && forestMask.at(i)) {
      hoi4terrain.setColourAtIndex(
          i, hoi4terrain.lookUp(
                 indexMaps.at("tree" + colourMapKey + gameTag).at(treeType)));
    }
  }
  auto cityIndices = civLayer.getAll(Arda::Civilization::TopographyType::CITY);
  for (auto cityIndex : cityIndices) {
    hoi4terrain.setColourAtIndex(cityIndex, hoi4terrain.lookUp(13));
  }
  auto farmIndices =
      civLayer.getAll(Arda::Civilization::TopographyType::FARMLAND);
  for (auto farmIndex : farmIndices) {
    hoi4terrain.setColourAtIndex(farmIndex, hoi4terrain.lookUp(5));
  }
  auto marshIndices =
      civLayer.getAll(Arda::Civilization::TopographyType::MARSH);
  for (auto marshIndex : marshIndices) {
    hoi4terrain.setColourAtIndex(marshIndex, hoi4terrain.lookUp(9));
  }

  Bmp::save8bit(hoi4terrain, path);
}

void ImageExporter::dump8BitRivers(const Fwg::Terrain::TerrainData &terrainData,
                                   const Fwg::Climate::ClimateData &climateIn,
                                   const std::string &path,
                                   const std::string &colourMapKey,
                                   const bool cut) const {
  Utils::Logging::logLine("ImageExporter::Writing rivers to ",
                          Fwg::Utils::userFilter(path, Cfg::Values().username));

  Image riverMap(Cfg::Values().width, Cfg::Values().height, 8);
  riverMap.colourtable = colourTables.at(colourMapKey + gameTag);
  for (auto i = 0; i < riverMap.size(); i++) {
    if (terrainData.elevationMeters.at(i) > 0.0) {
      riverMap.setColourAtIndex(i, riverMap.lookUp(255));
    } else {
      riverMap.setColourAtIndex(i, riverMap.lookUp(254));
    }
  }
  for (auto &river : climateIn.rivers) {
    for (int i = 0; i < river.pixels.size(); i++) {
      riverMap.setColourAtIndex(
          river.pixels[i],
          riverMap.lookUp(3 + static_cast<int>(river.getWeight(i) * 8.0)));
    }

    if (!river.isTributaryRiver()) {
      riverMap.setColourAtIndex(river.getSource(), riverMap.lookUp(0));
    } else {
      riverMap.setColourAtIndex(river.getCurrentEnd(), riverMap.lookUp(1));
    }
  }

  if (gameTag == "Vic3") {
    auto scaledMap = Util::scale(riverMap, 8192, 3616, false);
    Png::save(scaledMap, path + ".png");
  } else {
    riverMap.colourtableOverride = 0;
    Bmp::save8bit(riverMap, path + ".bmp");
  }
}

void ImageExporter::dump8BitTrees(
    const Fwg::Terrain::TerrainData &terrainData,
    const Fwg::Climate::ClimateData &climateIn,
    const Arda::Civilization::CivilizationLayer &civLayer,
    const std::string &path, const std::string &colourMapKey,
    const bool cut) const {
  const auto forestMask = Arda::Civilization::forestCoverageMask(
      civLayer, Fwg::Cfg::Values().processingArea);
  auto &conf = Cfg::Values();
  Utils::Logging::logLine("ImageExporter::Writing trees to ",
                          Fwg::Utils::userFilter(path, conf.username));
  constexpr auto factor = 3.4133333333333333333333333333333;
  const auto area = static_cast<std::size_t>(conf.width) * conf.height;
  if (conf.width <= 0 || conf.height <= 0 ||
      climateIn.forestTypes.size() != area ||
      climateIn.forestDensity.size() != area)
    throw std::invalid_argument("Invalid forest map dimensions");
  Image trees(static_cast<int>(conf.width / factor),
              static_cast<int>(conf.height / factor), 8);
  trees.colourtable = colourTables.at(colourMapKey + gameTag);
  // we have to remove all coastal trees, as the downscaling can cause trees to
  // appear in the water
  auto forestTypes = climateIn.forestTypes;

  // check if forestTypes is valid
  if (forestTypes.size() != conf.processingArea) {
    Utils::Logging::logLine("ImageExporter::Tree coverage size mismatch");
    return;
  }
  // Check canopy coverage dimensions.
  if (climateIn.forestDensity.size() != conf.processingArea) {
    Utils::Logging::logLine("ImageExporter::Canopy coverage size mismatch");
    return;
  }

  std::vector<int> offsets = {1, -1, conf.width,     -conf.width,
                              2, -2, 2 * conf.width, -2 * conf.width};
  for (auto i = 0; i < forestTypes.size(); i++) {
    for (auto offset : offsets) {
      if (i + offset < forestTypes.size() && i + offset >= 0) {
        if (terrainData.elevationMeters.at(i + offset) <= 0.0) {
          forestTypes[i] = Fwg::Climate::Detail::ForestType::NONE;
        }
      }
    }
  }

  for (auto i = 0; i < trees.height(); i++) {
    for (auto w = 0; w < trees.width(); w++) {
      const int refHeight =
          std::min(static_cast<int>(std::ceil(i * factor)), conf.height - 1);
      const int refWidth =
          std::min(static_cast<int>(w * factor), conf.width - 1);
      const auto sourceIndex =
          static_cast<std::size_t>(refHeight) * conf.width + refWidth;
      auto treeType = (int)forestTypes[sourceIndex];
      if (forestMask.at(sourceIndex)) {
        // map the colour from
        trees.setColourAtIndex(
            i * trees.width() + w,
            trees.lookUp(indexMaps.at(colourMapKey + gameTag).at(treeType)));
      }
    }
  }

  Bmp::save8bit(trees, path);
}

void ImageExporter::dumpDDSFiles(const std::vector<float> &heightMap,
                                 const std::string &path,
                                 const int maxFactor) const {
  Utils::Logging::logLine("ImageExporter::Writing DDS files");
  const auto &width = Cfg::Values().width;
  const auto &cfg = Cfg::Values();
  if (gameTag == "Hoi4") {
    if (width <= 0 || cfg.height <= 0 ||
        std::uint64_t(width) * cfg.height != heightMap.size() ||
        cfg.terrainConfig.seaLevel < 0 || cfg.terrainConfig.seaLevel > 254 ||
        maxFactor < 2 || maxFactor > std::min(width, cfg.height) ||
        !std::isfinite(cfg.terrainConfig.referenceAltitudeLow) ||
        cfg.terrainConfig.referenceAltitudeLow >= 0)
      throw std::invalid_argument(
          "Invalid HOI4 water export geometry or elevation scale");
    Rpx::Hoi4::waterColour(0, cfg.latitudeSouthDegrees,
                           cfg.latitudeSouthDegrees, cfg.latitudeNorthDegrees,
                           -cfg.terrainConfig.referenceAltitudeLow);
    for (float h : heightMap)
      if (!std::isfinite(h) || h < 0 || h > 255)
        throw std::invalid_argument("Invalid HOI4 encoded height");
  }

  for (auto factor = 2, counter = 0; factor <= maxFactor;
       factor *= 2, counter++) {
    auto tempPath{path};
    if (gameTag == "Hoi4")
      tempPath += std::to_string(counter);
    tempPath += ".dds";
    auto imageWidth = width / factor;
    auto imageHeight = Cfg::Values().height / factor;
    std::vector<uint8_t> pixels(imageWidth * imageHeight * 4, 0);

    for (auto h = 0; h < imageHeight; h++) {
      for (auto w = 0; w < imageWidth; w++) {
        auto referenceIndex = factor * h * width + factor * w;
        auto depth = Cfg::Values().terrainConfig.seaLevel == 0
                         ? 0.0f
                         : heightMap[referenceIndex] /
                               (float)Cfg::Values().terrainConfig.seaLevel;
        auto imageIndex =
            imageHeight * imageWidth - (h * imageWidth + (imageWidth - w));
        imageIndex *= 4;
        if (heightMap[referenceIndex] <= Cfg::Values().terrainConfig.seaLevel) {
          if (gameTag == "Hoi4") {
            const double latitude =
                cfg.latitudeSouthDegrees +
                (factor * h + 0.5) *
                    (cfg.latitudeNorthDegrees - cfg.latitudeSouthDegrees) /
                    cfg.height;
            const double maximum = -cfg.terrainConfig.referenceAltitudeLow;
            // Match the shallow endpoint to the exported offshore ceiling.
            constexpr double shallowHeight = 89;
            const double meters =
                cfg.terrainConfig.seaLevel == 0
                    ? 0
                    : std::max(0.0, shallowHeight - heightMap[referenceIndex]) /
                          shallowHeight * maximum;
            const auto colour = Rpx::Hoi4::waterColour(
                meters, latitude, cfg.latitudeSouthDegrees,
                cfg.latitudeNorthDegrees, maximum);
            pixels[imageIndex] = colour.getBlue();
            pixels[imageIndex + 1] = colour.getGreen();
            pixels[imageIndex + 2] = colour.getRed();
            pixels[imageIndex + 3] = 255;
            continue;
          }
          pixels[imageIndex] = static_cast<unsigned char>(200.0 * depth);
          pixels[imageIndex + 1] = static_cast<unsigned char>(150.0 * depth);
          pixels[imageIndex + 2] = static_cast<unsigned char>(100.0 * depth);
          pixels[imageIndex + 3] = 255;
        } else {
          pixels[imageIndex] = 100;
          pixels[imageIndex + 1] = 100;
          pixels[imageIndex + 2] = 50;
          pixels[imageIndex + 3] = 255;
        }
      }
    }
    Utils::Logging::logLine(
        "ImageExporter::Writing DDS files to ",
        Fwg::Utils::userFilter(tempPath, Cfg::Values().username));
    Arda::Gfx::Textures::writeDDS(imageWidth, imageHeight, pixels, tempPath,
                                  gli::format::FORMAT_BGR8_UNORM_PACK32);
  }
}

void ImageExporter::dumpTerrainColourmap(
    const Image &climateMap,
    const Arda::Civilization::CivilizationLayer &civLayer,
    const std::string &modPath, const std::string &mapName,
    const gli::format format, int scaleFactor, const bool cut) const {
  auto &cfg = Cfg::Values();
  Utils::Logging::logLine("ImageExporter::Writing terrain colourmap to ",
                          Utils::userFilter(modPath + mapName, cfg.username));

  // check if all inputs are valid
  if (climateMap.size() != cfg.processingArea) {
    Utils::Logging::logLine("ImageExporter::Climate map size mismatch");
    return;
  }
  // if (civLayer.urbanisation.size() != cfg.processingArea) {
  //   Utils::Logging::logLine("ImageExporter::Urbanisation size mismatch");
  //   return;
  // }

  const auto &height = climateMap.height();
  const auto &width = climateMap.width();
  int factor = scaleFactor;
  auto imageWidth = width / factor;
  auto imageHeight = height / factor;

  std::vector<uint8_t> pixels(imageWidth * imageHeight * 4, 0);
  auto cityIndices = civLayer.getAll(Arda::Civilization::TopographyType::CITY);
  auto portCityIndices =
      civLayer.getAll(Arda::Civilization::TopographyType::PORTCITY);
  for (auto portCityIndex : portCityIndices) {
    cityIndices.push_back(portCityIndex);
  }
  portCityIndices.clear();

  if (!cut) {
    for (auto h = 0; h < imageHeight; h++) {
      for (auto w = 0; w < imageWidth; w++) {
        auto colourmapIndex = factor * h * width + factor * w;
        const auto &c = climateMap[colourmapIndex];
        auto imageIndex =
            imageHeight * imageWidth - (h * imageWidth + (imageWidth - w));
        imageIndex *= 4;
        pixels[imageIndex] = c.getBlue();
        pixels[imageIndex + 1] = c.getGreen();
        pixels[imageIndex + 2] = c.getRed();
        if (gameTag == "Eu4" || gameTag == "Vic3") {
          pixels[imageIndex + 3] = 255;
        }
      }
    }
    if (gameTag == "Hoi4") // add city lights
    {
      for (int cityIndex : cityIndices) {
        int cityY = cityIndex / width;
        int cityX = cityIndex % width;

        // Adjust for factor (if climate map < image size)
        int imageY = cityY / factor;
        int imageX = cityX / factor;

        // Flip Y if image is stored bottom-up
        int flippedY = imageHeight - imageY - 1;

        int imageIndex = (flippedY * imageWidth + imageX) * 4;

        // Bright city lights: set alpha based on some heuristic
        pixels[imageIndex + 3] = 255; // or e.g. 128 for dimmer lights
      }
    }

  } else {
    // load base game colourmap
    pixels = Arda::Gfx::Textures::readDDS(gamePath + mapName);
    int maxY =
        static_cast<int>(1024 - cfg.imageImportConfig.maxY / (double)factor);
    int minY =
        static_cast<int>(1024 - cfg.imageImportConfig.minY / (double)factor);
    int maxX = static_cast<int>(cfg.imageImportConfig.maxX / (double)factor);
    int minX = static_cast<int>(cfg.imageImportConfig.minX / (double)factor);
    std::swap(minY, maxY);
    // cut it and reassign it
    pixels = Utils::Containers::cutBuffer(pixels, 2816, 1024, minX, maxX, minY,
                                          maxY, 4);
    if (cfg.imageImportConfig.scale) {
      pixels = Utils::Containers::scaleBuffer(
          pixels, abs(maxX - minX), abs(maxY - minY),
          cfg.imageImportConfig.scaleX / factor,
          cfg.imageImportConfig.scaleY / factor, 4,
          cfg.imageImportConfig.keepRatio);
    }
  }
  if (gameTag == "Vic3") {
    Arda::Gfx::Textures::writeMipMapDDS(imageWidth, imageHeight, pixels,
                                        modPath + mapName, format, true);
  } else {

    if (cfg.imageImportConfig.scale)
      Arda::Gfx::Textures::writeDDS(cfg.imageImportConfig.scaleX / factor,
                                    cfg.imageImportConfig.scaleY / factor,
                                    pixels, modPath + mapName, format);
    else
      Arda::Gfx::Textures::writeDDS(imageWidth, imageHeight, pixels,
                                    modPath + mapName, format);
  }
}

void ImageExporter::dumpWorldNormal(const Image &sobelMap,
                                    const std::string &path,
                                    const bool cut) const {
  Utils::Logging::logLine("ImageExporter::Writing normalMap to ",
                          Fwg::Utils::userFilter(path, Cfg::Values().username));
  int factor = 2; // image width and height are halved

  Bmp::save(Fwg::Gfx::Util::scaleInterpolation(sobelMap, factor),
            (path).c_str());
}

} // namespace Rpx::Gfx
