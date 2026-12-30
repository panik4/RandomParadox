#pragma once
#include "areas/ArdaProvince.h"
#include "entities/Colour.h"
#include "io/ImageExporter.h"
#include "io/Textures.h"
#include "rendering/Images.h"
#include "utils/Cfg.h"
#include <map>
namespace Rpx::Gfx::Hoi4 {
class ImageExporter : public Rpx::Gfx::ImageExporter {

public:
  // constructor/destructor
  ImageExporter();
  ImageExporter(const std::string &gamePath, const std::string &gameTag);
  ~ImageExporter();
  // member functions
  void dump8BitCities(
      const Fwg::Gfx::Image &climateIn,
      const std::vector<std::shared_ptr<Arda::ArdaProvince>> &provinces,
      const std::string &path, const std::string &colourMapKey,
      const bool cut = false) const;
};
} // namespace Rpx::Gfx::Hoi4
