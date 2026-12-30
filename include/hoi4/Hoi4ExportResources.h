#pragma once
#include "hoi4/Hoi4DataStructures.h"
#include <filesystem>

namespace Rpx::Hoi4 {
class ExportResources {
  std::filesystem::path root;
  std::vector<std::pair<std::filesystem::path, std::filesystem::path>> files;

public:
  ExportResources(const std::filesystem::path &root,
                  const Hoi4ExportOptions &options);
  void copyScripts(const std::filesystem::path &destination) const;
  void writeLocalisation(const std::filesystem::path &destination) const;
};
} // namespace Rpx::Hoi4
