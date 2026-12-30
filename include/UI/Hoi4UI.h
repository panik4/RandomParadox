#pragma once
#include "MapEditorModule.h"
#include "UI/UIElements.h"
#include "hoi4/Hoi4Generator.h"

using Hoi4Gen = Rpx::Hoi4::Generator;
namespace Rpx::UI::Hoi4 {
int showHoi4Configure(std::shared_ptr<Hoi4Gen> generator);
void showMilitaryCountrySummary(const Rpx::Hoi4::Hoi4Country &country);
bool showPoliticsEditor(const std::shared_ptr<Rpx::Hoi4::Hoi4Country> &country);
void showFactionEditor(Hoi4Gen &generator, const std::string &selectedCountry,
                       float selectionWidth = 200.0f);

class MapEditorModule final : public Rpx::UI::MapEditorModule {
public:
  unsigned
  showCountryEditor(const std::shared_ptr<Arda::Country> &country,
                    Fwg::UI::Elements::GridLayout &grid) const override;
  unsigned showStateEditor(const std::shared_ptr<Arda::ArdaRegion> &state,
                           Fwg::UI::Elements::GridLayout &grid) const override;
  void
  showCountryAggregates(const std::shared_ptr<Arda::Country> &country,
                        Fwg::UI::Elements::GridLayout &grid) const override;
  void showContinentAggregates(
      const std::shared_ptr<Arda::ArdaContinent> & /*continent*/,
      Fwg::UI::Elements::GridLayout &grid) const override;
};
}; // namespace Rpx::UI::Hoi4
