#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Rpx::Hoi4 {
struct ReportParts {
  std::vector<std::string> titles, openings, closings;
};
struct ReportScene {
  std::vector<std::string> fall, recovery;
};
struct GeographyFragment {
  std::string requiresFeature, fall, recovery;
};
struct CityReportCatalogue {
  std::map<std::string, ReportParts> reports;
  std::map<std::string, ReportScene> scenes;
  std::vector<std::string> landmarkNames, landmarkTypes;
  std::vector<GeographyFragment> geography;
  std::map<std::string, std::vector<std::string>> acknowledgements;
};
struct CityReportContext {
  std::string owner, city;
  int province;
  bool capital;
  std::set<std::string> geography;
};
struct CityReportText {
  std::string title, description, ownerOption, captorOption, observerOption;
};
CityReportCatalogue loadCityReportCatalogue(const std::string &path);
CityReportText composeCityReport(const CityReportCatalogue &catalogue,
                                 const CityReportContext &context,
                                 bool recovery);
} // namespace Rpx::Hoi4
