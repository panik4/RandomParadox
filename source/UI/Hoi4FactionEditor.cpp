#include "UI/Hoi4UI.h"
#include "misc/cpp/imgui_stdlib.h"
#include <algorithm>

namespace Rpx::UI::Hoi4 {
namespace {
bool moveFactionMember(std::vector<Rpx::Hoi4::Faction> &factions,
                       const std::string &tag, std::size_t destination) {
  for (std::size_t i = 0; i < factions.size(); ++i)
    if (i != destination && factions[i].factionLeader == tag)
      return false;
  for (std::size_t i = 0; i < factions.size(); ++i) {
    auto &faction = factions[i];
    auto &members = faction.memberTags;
    const auto member = std::ranges::find(members, tag);
    if (i == destination && member == members.end()) {
      members.push_back(tag);
      faction.authored = true;
    } else if (i != destination && member != members.end()) {
      members.erase(member);
      faction.authored = true;
    }
  }
  return true;
}
} // namespace

void showFactionEditor(Hoi4Gen &generator, const std::string &selectedCountry,
                       float selectionWidth) {
  using Arda::Utils::Ideology;
  using Rpx::Hoi4::Faction;
  static const Hoi4Gen *owner = nullptr;
  static std::string selectedId;
  static std::vector<Faction> draft;
  static std::vector<Faction> original;
  static std::size_t edited = 0;
  static bool editing = false;
  static std::string error;
  if (&generator != owner) {
    owner = &generator;
    editing = false;
    selectedId.clear();
    error.clear();
  }
  auto live = generator.factionDraft();
  if (editing && live != original) {
    editing = false;
    error = "Factions changed while editing. Open the faction again to edit "
            "the current roster.";
  }
  auto commit = [&](const std::vector<Faction> &candidate) {
    try {
      generator.applyFactionDraft(candidate);
      editing = false;
      error.clear();
    } catch (const std::exception &exception) {
      error = exception.what();
    }
  };
  if (!editing) {
    auto selected =
        std::ranges::find(live, selectedId, &Faction::faction_template);
    if (selected == live.end() && !live.empty()) {
      selected = live.begin();
      selectedId = selected->faction_template;
    }
    ImGui::SetNextItemWidth(selectionWidth);
    if (ImGui::BeginCombo("Faction", selected == live.end()
                                         ? "Select faction"
                                         : selected->name.c_str())) {
      for (const auto &faction : live) {
        ImGui::PushID(faction.faction_template.c_str());
        if (ImGui::Selectable(faction.name.c_str(),
                              faction.faction_template == selectedId))
          selectedId = faction.faction_template;
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
    if (selected != live.end()) {
      ImGui::Text("Leader: %s", selected->factionLeader.c_str());
      ImGui::Text("Ideology: %s",
                  Arda::Utils::ideologyToString.at(selected->ideology).c_str());
      for (const auto &tag : selected->memberTags) {
        const auto country = generator.ardaData.countries.find(tag);
        ImGui::BulletText("%s  %s", tag.c_str(),
                          country == generator.ardaData.countries.end()
                              ? ""
                              : country->second->name.c_str());
      }
      if (ImGui::Button("Edit faction")) {
        edited = static_cast<std::size_t>(selected - live.begin());
        draft = live;
        original = live;
        editing = true;
        error.clear();
      }
      ImGui::SameLine();
    }
    if (ImGui::Button("New faction")) {
      draft = live;
      original = live;
      edited = draft.size();
      draft.emplace_back();
      editing = true;
      error.clear();
    }
    const auto found = generator.ardaData.countries.find(selectedCountry);
    if (!editing && found != generator.ardaData.countries.end() &&
        !found->second->ownedRegions.empty()) {
      const auto country =
          std::static_pointer_cast<Rpx::Hoi4::Hoi4Country>(found->second);
      ImGui::Text("%s  %s", country->name.c_str(),
                  Arda::Utils::ideologyToString.at(country->ideology).c_str());
      ImGui::SetNextItemWidth(selectionWidth);
      if (ImGui::BeginCombo("Country membership",
                            country->faction ? country->faction->name.c_str()
                                             : "Independent")) {
        auto assign = [&](std::size_t index) {
          auto candidate = live;
          if (moveFactionMember(candidate, country->tag, index))
            commit(candidate);
          else
            error = "Choose a replacement leader before moving this country.";
        };
        if (ImGui::Selectable("Independent", !country->faction))
          assign(live.size());
        for (std::size_t i = 0; i < live.size(); ++i) {
          ImGui::PushID(live[i].faction_template.c_str());
          if (ImGui::Selectable(live[i].name.c_str(),
                                country->faction &&
                                    country->faction->faction_template ==
                                        live[i].faction_template))
            assign(i);
          ImGui::PopID();
        }
        ImGui::EndCombo();
      }
    }
  }
  if (editing) {
    auto &faction = draft.at(edited);
    ImGui::InputText("Faction name", &faction.name);
    int ideology = static_cast<int>(faction.ideology) - 1;
    const char *names[] = {"Fascism", "Democratic", "Communism", "Neutrality"};
    if (ImGui::Combo("Faction ideology", &ideology, names, IM_ARRAYSIZE(names)))
      faction.ideology = static_cast<Ideology>(ideology + 1);
    if (ImGui::BeginCombo("Leader", faction.factionLeader.empty()
                                        ? "Select country"
                                        : faction.factionLeader.c_str())) {
      for (const auto &[tag, country] : generator.ardaData.countries) {
        if (country->ownedRegions.empty())
          continue;
        ImGui::PushID(tag.c_str());
        if (ImGui::Selectable(country->name.c_str(),
                              tag == faction.factionLeader)) {
          if (moveFactionMember(draft, tag, edited)) {
            faction.factionLeader = tag;
            error.clear();
          } else {
            error =
                "Choose a replacement in the country's current faction first.";
          }
        }
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
    if (ImGui::BeginChild("Faction roster", ImVec2(0, 170), true)) {
      for (const auto &[tag, country] : generator.ardaData.countries) {
        if (country->ownedRegions.empty())
          continue;
        ImGui::PushID(tag.c_str());
        bool member = std::ranges::find(faction.memberTags, tag) !=
                      faction.memberTags.end();
        ImGui::BeginDisabled(tag == faction.factionLeader);
        if (ImGui::Checkbox((tag + "  " + country->name).c_str(), &member)) {
          if (!member)
            std::erase(faction.memberTags, tag);
          else if (!moveFactionMember(draft, tag, edited))
            error =
                "Choose a replacement in the country's current faction first.";
        }
        ImGui::EndDisabled();
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
    if (ImGui::Button("Apply faction changes")) {
      faction.authored = true;
      commit(draft);
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
      editing = false;
      error.clear();
    }
    if (!faction.faction_template.empty()) {
      ImGui::SameLine();
      if (ImGui::Button("Delete faction")) {
        auto candidate = draft;
        candidate.erase(candidate.begin() + edited);
        commit(candidate);
      }
    }
  }
  if (!error.empty())
    ImGui::TextWrapped("%s", error.c_str());
}
} // namespace Rpx::UI::Hoi4
