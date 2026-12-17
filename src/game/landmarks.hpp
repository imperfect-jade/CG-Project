#pragma once

#include "tile_templates.hpp"
#include <bitset>
#include <string_view>
#include <vector>

// Catalogue order is also the tie-breaker for simultaneous unlocks.
enum class Landmark { TownHall, Treehouse, Lighthouse, Watermill, Castle, Church, Camp, BearDen, Count };

struct LandmarkDefinition {
  const char* id;
  std::u32string_view name;
  TileTemplate tile;
  int target;
};

inline constexpr std::array<LandmarkDefinition, static_cast<int>(Landmark::Count)> landmarks{{
    {"landmark.town_hall", U"市政厅",     {{'V','V','V','V','V','V'},2}, 32},
    {"landmark.treehouse", U"森林树屋",   {{'F','F','F','F','F','F'},2}, 16},
    {"landmark.lighthouse",U"湖畔灯塔",   {{'W','W','W','W','G','G'},2}, 32},
    {"landmark.watermill", U"河畔水磨坊", {{'G','G','W','G','G','W'},2,true}, 10},
    {"landmark.castle",    U"山丘城堡",   {{'F','F','V','V','V','G'},2}, 10},
    {"landmark.church",    U"村庄教堂",   {{'V','V','V','V','G','G'},2}, 50},
    {"landmark.camp",      U"旅行者营地", {{'F','F','G','G','G','G'},2}, 200},
    {"landmark.bear_den",  U"熊的栖息地", {{'F','F','F','F','G','G'},2}, 100},
}};

inline const LandmarkDefinition& definition(Landmark id) {
  return landmarks[static_cast<int>(id)];
}

constexpr int base_template_count = tile_templates.size();
inline const TileTemplate& tile_definition(int index) {
  return index < base_template_count ? tile_templates[index] : landmarks[index-base_template_count].tile;
}

struct PlayerProfile {
  std::bitset<landmarks.size()> unlocked;
  int quests = 0, placements = 0, forests = 0;
  bool has(Landmark id) const { return unlocked[static_cast<int>(id)]; }
};

struct RegionMap;

struct Achievements {
  PlayerProfile profile;
  int perfects = 0;
  int counted_turns = -1;
  std::vector<Landmark> discoveries;

  void record(const RegionMap& after, int completed_quests, bool perfect);
};
