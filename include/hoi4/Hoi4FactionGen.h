#pragma once
#include "hoi4/Hoi4DataStructures.h"

namespace Rpx::Hoi4 {
struct FactionNameCatalogue {
  std::map<std::string, std::vector<std::string>> patterns;
};
struct FactionFoundingScripts {
  std::string effects, templates, localisation;
};
FactionNameCatalogue loadFactionNameCatalogue(const std::string &path);
FactionFoundingScripts
generateFactionFoundingScripts(const Hoi4Data &data,
                               const FactionNameCatalogue &catalogue);
void generateFactionIdentity(
    Faction &faction, const Hoi4Country &leader,
    const std::vector<std::shared_ptr<Faction>> &existing);
std::string factionDefinitions(const Hoi4Data &data);
std::string factionGoalDefinitions(const Hoi4Data &data);
std::string factionLocalisation(const Hoi4Data &data);
} // namespace Rpx::Hoi4
