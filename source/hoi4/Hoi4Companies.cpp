#include "hoi4/Hoi4Companies.h"
#include <algorithm>
#include <boost/property_tree/json_parser.hpp>
#include <cctype>
#include <fstream>
#include <random>
#include <set>
#include <stdexcept>

namespace Rpx::Hoi4 {
namespace {
const std::set<std::string> groups{"tank_manufacturer", "materiel_manufacturer",
                                   "aircraft_manufacturer",
                                   "naval_manufacturer", "industrial_concern"};
bool identifier(const std::string &text) {
  return !text.empty() &&
         std::all_of(text.begin(), text.end(), [](unsigned char c) {
           return std::isalnum(c) || c == '_';
         });
}
std::string clean(const std::string &text) {
  std::string result;
  for (unsigned char c : text) {
    if (c < 32 || std::isspace(c)) {
      if (!result.empty() && result.back() != ' ')
        result += ' ';
    } else
      result += static_cast<char>(c);
  }
  if (!result.empty() && result.back() == ' ')
    result.pop_back();
  return result;
}
std::string quoted(const std::string &text) {
  std::string result = "\"";
  for (char c : text) {
    if (c == '\\' || c == '"')
      result += '\\';
    result += c;
  }
  return result + '"';
}
std::string folded(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return text;
}
uint64_t hashText(const std::string &text) {
  uint64_t value = 14695981039346656037ull;
  for (unsigned char c : text) {
    value ^= c;
    value *= 1099511628211ull;
  }
  return value;
}
void validateCatalogue(const CompanyCatalogue &catalogue) {
  std::map<std::string, int> counts;
  std::set<std::string> ids;
  for (const auto &profile : catalogue) {
    if (!profile.id.starts_with("rpx_company_") || !identifier(profile.id) ||
        !groups.contains(profile.group) || clean(profile.label).empty() ||
        clean(profile.label) != profile.label || !ids.insert(profile.id).second)
      throw std::runtime_error("Invalid company profile: " + profile.id);
    ++counts[profile.group];
  }
  if (catalogue.size() != 36 ||
      std::any_of(groups.begin(), groups.end(), [&](const auto &group) {
        return counts[group] != (group == "materiel_manufacturer" ? 4 : 8);
      }))
    throw std::runtime_error("Company catalogue requires four materiel "
                             "profiles and eight per other group");
}
void validateAssignments(const Hoi4Country &country,
                         const CompanyCatalogue &catalogue) {
  std::map<std::string, int> counts;
  std::set<std::string> ids, names;
  for (const auto &assignment : country.companies) {
    const auto profile =
        std::find_if(catalogue.begin(), catalogue.end(), [&](const auto &p) {
          return p.id == assignment.profileId;
        });
    if (profile == catalogue.end() ||
        !ids.insert(assignment.profileId).second ||
        clean(assignment.displayName).empty() ||
        clean(assignment.displayName) != assignment.displayName ||
        !names.insert(folded(assignment.displayName)).second)
      throw std::runtime_error("Invalid company assignments for " +
                               country.tag + "; regenerate country details");
    ++counts[profile->group];
  }
  if (country.companies.size() != 20 ||
      std::any_of(groups.begin(), groups.end(),
                  [&](const auto &group) { return counts[group] != 4; }))
    throw std::runtime_error("Country " + country.tag +
                             " requires four companies per group");
}
std::string read(const std::filesystem::path &path) {
  std::ifstream input(path, std::ios::binary);
  if (!input)
    throw std::runtime_error("Cannot read company resource: " + path.string());
  return {std::istreambuf_iterator<char>(input), {}};
}
void write(const std::filesystem::path &path, const std::string &text) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  output.write(text.data(), static_cast<std::streamsize>(text.size()));
  if (!output)
    throw std::runtime_error("Cannot write company resource: " + path.string());
}

struct Token {
  std::string value;
  size_t begin, end;
};
std::vector<Token> tokens(const std::string &text) {
  std::vector<Token> result;
  for (size_t i = 0; i < text.size();) {
    const auto c = static_cast<unsigned char>(text[i]);
    if (std::isspace(c) ||
        (i == 0 && text.compare(0, 3, "\xef\xbb\xbf") == 0)) {
      i += i == 0 && c == 0xef ? 3 : 1;
      continue;
    }
    if (c == '#') {
      const auto end = text.find('\n', i);
      i = end == std::string::npos ? text.size() : end + 1;
      continue;
    }
    const auto begin = i++;
    if (c == '"') {
      bool closed = false;
      while (i < text.size()) {
        if (text[i] == '\\')
          i += std::min<size_t>(2, text.size() - i);
        else if (text[i++] == '"') {
          closed = true;
          break;
        }
      }
      if (!closed)
        throw std::runtime_error(
            "Unterminated quote in company compatibility input");
    } else if (std::string("{}=<>!").find(static_cast<char>(c)) ==
               std::string::npos) {
      while (i < text.size() &&
             !std::isspace(static_cast<unsigned char>(text[i])) &&
             std::string("{}=<>!#\"").find(text[i]) == std::string::npos)
        ++i;
    }
    result.push_back({text.substr(begin, i - begin), begin, i});
  }
  return result;
}
size_t closing(const std::vector<Token> &t, size_t open) {
  int depth = 1;
  for (size_t i = open + 1; i < t.size(); ++i) {
    if (t[i].value == "{")
      ++depth;
    if (t[i].value == "}" && --depth == 0)
      return i;
  }
  throw std::runtime_error("Unbalanced company definition near " +
                           t[open].value);
}
} // namespace

CompanyCatalogue loadCompanyCatalogue(const std::filesystem::path &path) {
  boost::property_tree::ptree root;
  try {
    boost::property_tree::read_json(path.string(), root);
    CompanyCatalogue result;
    for (const auto &[key, node] : root)
      result.push_back({node.get<std::string>("id"),
                        node.get<std::string>("group"),
                        node.get<std::string>("label")});
    validateCatalogue(result);
    return result;
  } catch (const std::exception &error) {
    throw std::runtime_error("Cannot load company catalogue " + path.string() +
                             ": " + error.what());
  }
}

void assignCompanies(Hoi4Country &country, const CompanyCatalogue &catalogue,
                     uint64_t seed) {
  validateCatalogue(catalogue);
  if (!country.companies.empty()) {
    validateAssignments(country, catalogue);
    return;
  }
  std::mt19937_64 random(seed ^ hashText("rpx_companies:" + country.tag));
  std::set<std::string> surnameSet, placeSet;
  const auto culture = country.getPrimaryCulture();
  if (culture && culture->language) {
    const auto &vocabulary = culture->language->vocabulary;
    if (const auto found = vocabulary.find("Surnames");
        found != vocabulary.end())
      for (const auto &name : found->second)
        if (!clean(name).empty())
          surnameSet.insert(Arda::Language::capitaliseName(clean(name)));
  }
  for (const auto &region : country.ownedRegions)
    if (region && !clean(region->name).empty())
      placeSet.insert(clean(region->name));
  std::vector<std::string> surnames(surnameSet.begin(), surnameSet.end()),
      places(placeSet.begin(), placeSet.end());
  const auto fallback = clean(!country.adjective.empty() ? country.adjective
                              : !country.name.empty()    ? country.name
                                                         : country.tag);
  std::set<std::string> used;
  std::vector<CompanyAssignment> assignments;
  for (const auto &group : groups) {
    CompanyCatalogue profiles;
    for (const auto &profile : catalogue)
      if (profile.group == group)
        profiles.push_back(profile);
    std::sort(profiles.begin(), profiles.end(),
              [](const auto &a, const auto &b) { return a.id < b.id; });
    std::shuffle(profiles.begin(), profiles.end(), random);
    for (size_t index = 0; index < 4; ++index) {
      const auto &profile = profiles[index];
      std::string name;
      for (int attempt = 0; attempt < 16; ++attempt) {
        const auto &pool = surnames.empty() ? places
                           : places.empty() ? surnames
                           : (random() & 1) ? surnames
                                            : places;
        const auto base = pool.empty()
                              ? fallback
                              : pool[std::uniform_int_distribution<size_t>(
                                    0, pool.size() - 1)(random)];
        name = base + " " + profile.label;
        if (!used.contains(folded(name)))
          break;
      }
      const auto base = name;
      for (int suffix = 2; used.contains(folded(name)); ++suffix)
        name = base + " " + std::to_string(suffix);
      used.insert(folded(name));
      assignments.push_back({profile.id, name});
    }
  }
  country.companies = std::move(assignments);
  validateAssignments(country, catalogue);
}

CompanyArtifacts
companyPoolScripts(const std::vector<std::shared_ptr<Hoi4Country>> &countries,
                   const CompanyCatalogue &catalogue) {
  validateCatalogue(catalogue);
  std::map<std::string, std::map<std::string, std::string>> selected;
  std::set<std::string> tags;
  for (const auto &country : countries) {
    if (!country || country->ownedRegions.empty())
      continue;
    if (country->tag.size() != 3 ||
        !std::all_of(country->tag.begin(), country->tag.end(),
                     [](unsigned char c) {
                       return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
                     }) ||
        !tags.insert(country->tag).second)
      throw std::runtime_error("Invalid or duplicate company country tag");
    validateAssignments(*country, catalogue);
    for (const auto &assignment : country->companies)
      selected[assignment.profileId][country->tag] = assignment.displayName;
  }
  std::string triggers = "rpx_is_generated_country = { OR = { always = no ";
  for (const auto &tag : tags)
    triggers += "tag = " + tag + " ";
  triggers += "} }\n";
  std::string scripted, loc = "\xef\xbb\xbf"
                              "l_english:\n";
  auto profiles = catalogue;
  std::sort(profiles.begin(), profiles.end(),
            [](const auto &a, const auto &b) { return a.id < b.id; });
  for (const auto &profile : profiles) {
    triggers += profile.id + "_eligible = { OR = { always = no ";
    scripted += "defined_text = { name = " + profile.id + "_name\n";
    for (const auto &[tag, name] : selected[profile.id]) {
      triggers += "tag = " + tag + " ";
      const auto key = tag + "_" + profile.id;
      scripted += "text = { trigger = { tag = " + tag +
                  " } localization_key = " + key + " }\n";
      loc += " " + key + ":0 " + quoted(name) + "\n";
    }
    triggers += "} }\n";
    scripted += "text = { localization_key = " + profile.id + " } }\n";
  }
  return {
      {"common/scripted_triggers/rpx_company_pools.txt", triggers},
      {"common/scripted_localisation/rpx_company_names.txt", scripted},
      {"localisation/english/rpx_company_country_names_l_english.yml", loc}};
}

std::string excludeVanillaCompanies(const std::string &text, bool mios) {
  const auto t = tokens(text);
  std::vector<std::pair<size_t, std::string>> insertions;
  const std::string gate = "\n NOT = { rpx_is_generated_country = yes }\n";
  auto restrictDefinition = [&](size_t open, size_t end, bool inherited) {
    for (size_t i = open + 1; i + 2 < end; ++i) {
      if (t[i + 1].value == "=" && t[i + 2].value == "{") {
        if (t[i].value == "allowed") {
          const auto close = closing(t, i + 2);
          if (text.substr(t[i + 2].end, t[close].begin - t[i + 2].end)
                  .find("rpx_is_generated_country") == std::string::npos)
            insertions.emplace_back(t[i + 2].end, gate);
          return;
        }
        i = closing(t, i + 2);
      }
    }
    // Included MIOs inherit the already-restricted base allowed block. Adding
    // an override here would discard the base's original eligibility rules.
    if (!inherited)
      insertions.emplace_back(t[open].end, "\n allowed = {" + gate + "}\n");
  };
  if (mios) {
    for (size_t i = 0; i + 2 < t.size(); ++i) {
      if (t[i + 1].value != "=" || t[i + 2].value != "{")
        continue;
      const auto end = closing(t, i + 2);
      bool inherited = false;
      for (size_t j = i + 3; j < end; ++j) {
        if (t[j].value == "include" && j + 1 < end && t[j + 1].value == "=")
          inherited = true;
        if (t[j].value == "{")
          j = closing(t, j);
      }
      if (!t[i].value.starts_with("rpx_company_"))
        restrictDefinition(i + 2, end, inherited);
      i = end;
    }
  } else {
    // Locate complete company-category blocks independently. Some vanilla files
    // have unrelated malformed spirit blocks; those bytes are never rewritten.
    for (size_t i = 0; i + 2 < t.size(); ++i) {
      if (!groups.contains(t[i].value) || t[i + 1].value != "=" ||
          t[i + 2].value != "{")
        continue;
      const auto end = closing(t, i + 2);
      for (size_t j = i + 3; j + 2 < end; ++j) {
        if (t[j + 1].value == "=" && t[j + 2].value == "{") {
          const auto close = closing(t, j + 2);
          if (!t[j].value.starts_with("rpx_company_"))
            restrictDefinition(j + 2, close, false);
          j = close;
        }
      }
      i = end;
    }
  }
  auto result = text;
  std::sort(insertions.rbegin(), insertions.rend());
  for (const auto &[offset, insertion] : insertions)
    result.insert(offset, insertion);
  return result;
}

void writeCompanyPools(
    const std::filesystem::path &modRoot, const std::filesystem::path &gameRoot,
    const std::vector<std::shared_ptr<Hoi4Country>> &countries,
    const CompanyCatalogue &catalogue) {
  auto artifacts = companyPoolScripts(countries, catalogue);
  for (const auto &family :
       {"common/ideas",
        "common/military_industrial_organization/organizations"}) {
    const auto source = gameRoot / family;
    if (!std::filesystem::is_directory(source))
      throw std::runtime_error("Missing vanilla company directory: " +
                               source.string());
    std::set<std::filesystem::path> paths;
    for (const auto &entry :
         std::filesystem::recursive_directory_iterator(source))
      if (entry.is_regular_file() && entry.path().extension() == ".txt")
        paths.insert(entry.path().lexically_relative(gameRoot));
    const auto destination = modRoot / family;
    if (std::filesystem::is_directory(destination))
      for (const auto &entry :
           std::filesystem::recursive_directory_iterator(destination))
        if (entry.is_regular_file() && entry.path().extension() == ".txt")
          paths.insert(entry.path().lexically_relative(modRoot));
    for (const auto &relative : paths) {
      const auto effective = std::filesystem::exists(modRoot / relative)
                                 ? modRoot / relative
                                 : gameRoot / relative;
      const auto original = read(effective);
      std::string changed;
      try {
        changed = excludeVanillaCompanies(original, std::string(family) !=
                                                        "common/ideas");
      } catch (const std::exception &error) {
        throw std::runtime_error("Company eligibility override failed for " +
                                 effective.string() + ": " + error.what());
      }
      if (changed != original)
        artifacts[relative] = std::move(changed);
    }
  }
  // Validate all inputs before publishing any company overrides.
  for (const auto &[relative, text] : artifacts)
    write(modRoot / relative, text);
}
} // namespace Rpx::Hoi4
