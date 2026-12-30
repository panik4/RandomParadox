#pragma once
#include "characters/Character.h"
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace Rpx::Hoi4 {
struct MilitaryAdvisorRule {
  std::string trait, family, slot, service, direction, script;
  std::vector<std::string> preferences;
  int tier = 0, amount = 0;
};
using MilitaryAdvisorRules = std::vector<MilitaryAdvisorRule>;
MilitaryAdvisorRules
loadMilitaryAdvisorRules(const std::filesystem::path &directory);
std::string militaryAdvisorSlot(Arda::Type type);
std::map<std::string, std::vector<std::string>>
militaryAdvisorRoster(const MilitaryAdvisorRules &rules,
                      const std::string &countryTag, uint64_t seed);
std::string militaryAdvisorScript(const MilitaryAdvisorRule &rule,
                                  const std::string &advisorId);
} // namespace Rpx::Hoi4
