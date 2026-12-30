#pragma once
#include "hoi4/Hoi4Country.h"
#include <cstdint>
#include <filesystem>
#include <map>

namespace Rpx::Hoi4 {
struct CompanyProfile {
  std::string id, group, label;
};
using CompanyCatalogue = std::vector<CompanyProfile>;
CompanyCatalogue loadCompanyCatalogue(const std::filesystem::path &path);
void assignCompanies(Hoi4Country &country, const CompanyCatalogue &catalogue,
                     uint64_t seed);
using CompanyArtifacts = std::map<std::filesystem::path, std::string>;
CompanyArtifacts
companyPoolScripts(const std::vector<std::shared_ptr<Hoi4Country>> &countries,
                   const CompanyCatalogue &catalogue);
// Preserves the original script outside inserted eligibility conditions.
std::string excludeVanillaCompanies(const std::string &text, bool mios);
void writeCompanyPools(
    const std::filesystem::path &modRoot, const std::filesystem::path &gameRoot,
    const std::vector<std::shared_ptr<Hoi4Country>> &countries,
    const CompanyCatalogue &catalogue);
} // namespace Rpx::Hoi4
