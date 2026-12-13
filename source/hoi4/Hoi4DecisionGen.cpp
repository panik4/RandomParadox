#include "hoi4/Hoi4DecisionGen.h"
#include <algorithm>

namespace Rpx::Hoi4::DecisionGen {

void generateResourceDecisions(
    Rpx::Hoi4::DecisionData &decisionData, const int numDecisions,
    const std::vector<std::shared_ptr<Arda::ArdaRegion>> &ardaRegions) {
  const auto &config = Fwg::Cfg::Values();
  std::vector<std::string> decisions;
  const std::vector<std::string> resources = {
      "coal", "oil", "steel", "aluminium", "rubber", "chromium", "tungsten"};
  std::vector<std::shared_ptr<Arda::ArdaRegion>> landRegions;
  for (const auto &region : ardaRegions) {
    if (region && region->areaType == Fwg::Areas::AreaType::Land)
      landRegions.push_back(region);
  }
  if (numDecisions <= 0 || landRegions.empty()) {
    decisionData.resourceDecisions.clear();
    return;
  }
  const auto resourceTemplate = Fwg::Parsing::readFile(
      config.resourcePath + "/hoi4/common/decisions/resourceTemplate.txt");

  for (const auto &resource : resources) {
    // Steel gets four shares; the other six resources get one each.
    const int weight = resource == "steel" ? 4 : 1;
    const int target = std::min(
        static_cast<int>(landRegions.size()),
        static_cast<int>(static_cast<long long>(numDecisions) * weight / 10));
    auto candidates = landRegions;
    for (int i = 0; i < target; ++i) {
      std::string decision = resourceTemplate;

      const auto index =
          RandNum::getRandom(static_cast<int>(candidates.size()) - 1);
      const auto region = candidates[index];
      candidates[index] = candidates.back();
      candidates.pop_back();

      auto resourceAmount = resource == "steel" ? RandNum::getRandom(8, 24)
                                                : RandNum::getRandom(2, 16);
      auto ppCost = resourceAmount * 4 + RandNum::getRandom(-4, 4);
      auto requiredExcavationLevel = RandNum::getRandom(1, 5);
      auto factoryCost = RandNum::getRandom(2, 4);

      Fwg::Parsing::replaceOccurences(decision, "templateStateID",
                                      std::to_string(region->ID + 1));
      Fwg::Parsing::replaceOccurences(decision, "templateResourceType",
                                      resource);
      Fwg::Parsing::replaceOccurences(decision, "templateResourceAmount",
                                      std::to_string(resourceAmount));
      Fwg::Parsing::replaceOccurences(decision, "templatePPCost",
                                      std::to_string(ppCost));
      Fwg::Parsing::replaceOccurences(decision, "templateExcavationLevel",
                                      std::to_string(requiredExcavationLevel));
      Fwg::Parsing::replaceOccurences(decision, "templateFactoryCost",
                                      std::to_string(factoryCost));

      decisionData.decisionNames["develop_" + std::to_string(region->ID + 1) +
                                 "_" + resource + "_deposits"] =
          "Develop " + resource + " in " + region->name;
      decisions.push_back(decision);
    }
  }
  decisionData.resourceDecisions = decisions;
}

void generateDecisions(
    Rpx::Hoi4::DecisionData &decisionData,
    const std::vector<std::shared_ptr<Arda::ArdaRegion>> &ardaRegions) {
  decisionData.decisionNames.clear();
  decisionData.resourceDecisions.clear();
  generateResourceDecisions(decisionData, 700, ardaRegions);
}

} // namespace Rpx::Hoi4::DecisionGen
