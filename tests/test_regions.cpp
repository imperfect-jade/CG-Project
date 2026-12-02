#include "game/rules.hpp"

#include <cassert>

namespace {
Tile mono(char type) { return {{type, type, type, type, type, type}, 0, 0}; }
PlacedTile at(int q, int r, Tile tile) { return {{q, r}, tile}; }
}

int main() {
  const Tile forest = mono('F');
  const Tile grass = mono('G');
  const auto isolated = analyze_regions({at(0, 0, forest)});
  assert(isolated.regions.size() == 1);
  assert(isolated.regions[0].terrain == 'F');
  assert(isolated.regions[0].size == 1 && isolated.regions[0].open_edges == 6);
  assert(region_growth_points(1) == 5);
  assert(region_growth_points(2) == 10);
  assert(region_growth_points(4) == 15);
  assert(region_growth_points(8) == 20);
  assert(region_growth_points(16) == 25);
  assert(region_growth_points(32) == 30);

  const auto shore = analyze_regions({at(0, 0, forest), at(0, 1, grass)});
  assert(shore.regions[0].open_edges == 5);
  const auto merged = analyze_regions({at(0, 0, forest), at(2, 0, forest), at(1, 0, forest)});
  assert(merged.regions.size() == 1 && merged.regions[0].size == 3);
  assert(merged.regions[0].open_edges == 14);
  assert(merged.region_for(0, 'F') == merged.region_for(2, 'F'));

  const Tile mixed{{'F','F','F','W','W','W'}, 7, 0};
  const auto two_types = analyze_regions({at(0, 0, mixed)});
  assert(two_types.regions.size() == 2);
  assert(two_types.region_for(0, 'F') != two_types.region_for(0, 'W'));
  assert(two_types.regions[two_types.region_for(0, 'F')].open_edges == 3);
  assert(two_types.regions[two_types.region_for(0, 'W')].open_edges == 3);

  assert(milestone_tiles(0, 3) == 0);
  assert(milestone_tiles(0, 4) == 2);
  assert(milestone_tiles(3, 17) == 9);
  assert(milestone_tiles(8, 17) == 4);
  assert(milestone_tiles(16, 17) == 0);
}
