#include "hoi4/Hoi4ExportResources.h"
#include "hoi4/Hoi4Parsing.h"
#include <boost/property_tree/json_parser.hpp>
#include <stdexcept>

namespace Rpx::Hoi4 {
namespace {
std::filesystem::path relativePath(const std::string &text) {
  const std::filesystem::path path(text);
  if (path.empty() || path.is_absolute() || path.has_root_name())
    throw std::runtime_error("Invalid export component path: " + text);
  for (const auto &part : path)
    if (part == ".." || part == ".")
      throw std::runtime_error("Invalid export component path: " + text);
  return path;
}
} // namespace
ExportResources::ExportResources(const std::filesystem::path &resourceRoot,
                                 const Hoi4ExportOptions &options)
    : root(resourceRoot) {
  boost::property_tree::ptree catalogue;
  boost::property_tree::read_json(
      (root / "export_components/catalogue.json").string(), catalogue);
  const bool ai = options.customAiAndNationalSystems;
  const bool decisions = options.customDecisions;
  const bool focus = options.focusTreesEventsAndDiplomacy;
  const std::set<std::string> selected = {
      "shared",
      ai ? "ai" : "",
      decisions ? "decisions" : "",
      focus ? "focus" : "",
      ai || focus ? "ai_or_focus" : "",
      ai || decisions ? "ai_or_decisions" : "",
      ai || decisions || focus ? "any_system" : "",
      decisions && focus ? "diplomacy_decisions" : "",
      "startup_" + std::to_string(ai) + "_" + std::to_string(focus)};
  std::set<std::filesystem::path> targets;
  for (const auto &[component, definition] :
       catalogue.get_child("components")) {
    if (!selected.contains(component))
      continue;
    for (const auto &[key, entry] : definition.get_child("files")) {
      const auto source =
          relativePath(!ai ? entry.get<std::string>(
                                 "without_ai", entry.get<std::string>("source"))
                           : entry.get<std::string>("source"));
      const auto destination =
          relativePath(entry.get<std::string>("destination"));
      if (!std::filesystem::is_regular_file(root / source) ||
          !targets.insert(destination).second)
        throw std::runtime_error("Missing or duplicate export component: " +
                                 source.string());
      files.emplace_back(source, destination);
    }
  }
}
void ExportResources::copyScripts(
    const std::filesystem::path &destination) const {
  for (const auto &[source, target] : files) {
    const auto relative = target.generic_string();
    if (relative.starts_with("localisation/") ||
        relative.starts_with("common/national_focus/"))
      continue;
    std::filesystem::create_directories((destination / target).parent_path());
    std::filesystem::copy_file(
        root / source, destination / target,
        std::filesystem::copy_options::overwrite_existing);
  }
}
void ExportResources::writeLocalisation(
    const std::filesystem::path &destination) const {
  for (const auto &entry :
       std::filesystem::directory_iterator(root / "localisation/english")) {
    const auto target = entry.path().filename();
    if (!entry.is_regular_file() || target.extension() != ".yml" ||
        target.string().starts_with("rpx_tree_"))
      continue;
    auto content = Fwg::Parsing::readFile(entry.path().string());
    if (content.starts_with("\xef\xbb\xbf"))
      content.erase(0, 3);
    Rpx::Parsing::replaceOccurences(content, "l_english:", "l_language:");
    auto filename = target.filename().string();
    Rpx::Parsing::replaceOccurences(filename, "l_english", "l_language");
    Parsing::Writing::Detail::localisationWrite(
        (destination / "localisation/language" / filename).string(), content,
        true);
  }
}
} // namespace Rpx::Hoi4
