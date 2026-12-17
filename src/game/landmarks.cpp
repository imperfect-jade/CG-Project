#include "landmarks.hpp"
#include "rules.hpp"

void Achievements::record(const RegionMap& after, int completed_quests, bool perfect) {
  // Only regions touching the new tile can grow or merge.
  const auto newest = after.tile_regions.size() - 1;
  auto region = [&](char terrain) {
    const int index = after.region_for(newest,terrain);
    return index < 0 ? RegionInfo{} : after.regions[index];
  };
  const auto forest = region('F');
  const auto water = region('W');
  if (int(newest)>counted_turns) {
    counted_turns=int(newest);
    ++profile.placements;
    profile.quests += completed_quests;
    if (forest.size) ++profile.forests;
  }
  if (perfect) ++perfects;

  auto check = [&](Landmark id, int progress) {
    if (profile.has(id) || progress < definition(id).target) return;
    profile.unlocked.set(static_cast<int>(id));
    discoveries.push_back(id);
  };
  check(Landmark::TownHall, region('V').size);
  check(Landmark::Treehouse, forest.size);
  check(Landmark::Lighthouse, water.size);
  check(Landmark::Watermill, water.rivers);
  check(Landmark::Castle, perfects);
  check(Landmark::Church, profile.quests);
  check(Landmark::Camp, profile.placements);
  check(Landmark::BearDen, profile.forests);
}
