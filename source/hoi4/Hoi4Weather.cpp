#include "hoi4/Hoi4Weather.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace Rpx::Hoi4 {
std::vector<WeatherExport>
convertWeather(const Arda::SuperRegion &region,
               const std::map<std::string, double> &chances,
               double deviationFactor) {
  if (region.weatherMonths.size() != 12)
    throw std::runtime_error("Incomplete superregion weather");
  if (!std::isfinite(deviationFactor))
    throw std::invalid_argument("Invalid weather deviation factor");
  for (const auto &[name, value] : chances)
    if (!std::isfinite(value) || value < 0)
      throw std::invalid_argument("Invalid weather chance");
  if (!std::isfinite(region.annualPrecipitationMm) ||
      region.annualPrecipitationMm < 0)
    throw std::runtime_error("Invalid annual precipitation");
  const double wetness =
      std::clamp(region.annualPrecipitationMm / 3000.0, 0.0, 1.0);
  std::vector<WeatherExport> result;
  result.reserve(12);
  for (const auto &month : region.weatherMonths) {
    if (!std::isfinite(month.temperatureCelsius) ||
        !std::isfinite(month.deviation))
      throw std::runtime_error("Invalid superregion weather");
    const double heat =
        std::clamp((month.temperatureCelsius + 40.0) / 80.0, 0.0, 1.0);
    WeatherExport weather{};
    weather.temperatureLow = month.temperatureCelsius;
    weather.temperatureHigh =
        month.temperatureCelsius + month.deviation * deviationFactor;
    weather.lightRain =
        chances.at("baseLightRainChance") * (1.0 - heat) * wetness;
    weather.heavyRain = chances.at("baseHeavyRainChance") * heat * wetness;
    weather.mud = chances.at("baseMudChance") *
                  (2.0 * weather.heavyRain + weather.lightRain);
    weather.blizzard =
        std::clamp(chances.at("baseBlizzardChance") - heat, 0.0, 0.2) * wetness;
    weather.sandstorm =
        std::clamp((heat - 0.8) * chances.at("baseSandstormChance"), 0.0, 0.1) *
        std::clamp(0.2 - wetness, 0.0, 0.2);
    weather.snow =
        std::clamp(chances.at("baseSnowChance") - heat, 0.0, 0.2) * wetness;
    for (double *chance :
         {&weather.lightRain, &weather.heavyRain, &weather.blizzard,
          &weather.sandstorm, &weather.snow})
      *chance = std::clamp(*chance, 0.0, 1.0);
    weather.clear = 1.0 - weather.lightRain - weather.heavyRain -
                    weather.blizzard - weather.sandstorm - weather.snow;
    if (weather.clear < 0.0) {
      const auto total = 1.0 - weather.clear;
      weather.lightRain /= total;
      weather.heavyRain /= total;
      weather.blizzard /= total;
      weather.sandstorm /= total;
      weather.snow /= total;
      weather.clear = 0.0;
    }
    weather.mud = std::clamp(chances.at("baseMudChance") *
                                 (2.0 * weather.heavyRain + weather.lightRain),
                             0.0, 1.0);
    result.push_back(weather);
  }
  return result;
}
} // namespace Rpx::Hoi4
