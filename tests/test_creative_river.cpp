#include "app/app_state.hpp"
#include "game/river.hpp"

#include <cassert>

namespace {
Tile lake() { return Tile{tile_definition(2).edges, 2}; }
Tile straight() { return Tile{tile_definition(18).edges, 18}; }
bool same_outlets(const Tile& a, const Tile& b) {
  for (int d = 0; d < 6; ++d)
    if (a.edge(d) != b.edge(d)) return false;
  return true;
}
}

int main() {
  // Snap off preserves the template shape; snap on connects to nearby water.
  Creative e;
  e.start({});
  e.select_slot(2);
  e.cursor = {0, 1};
  assert(e.place());
  assert((e.board.size() == 1 && e.board[0].coord == HexCoord{0, 1}));

  e.select_slot(3);
  e.cursor = {};
  assert(e.preview().template_index == 18);
  assert(!e.river_snap);
  assert(e.preview().edges == tile_definition(18).edges && e.preview().rotation == 0);

  e.river_snap = true;
  Tile expected = straight();
  orient_river(expected, e.board, {}, 0);
  assert(e.preview().template_index == expected.template_index);
  assert(e.preview().rotation == expected.rotation);
  assert(e.preview().edges == expected.edges);
  assert(e.preview().edge(0) == 'W');

  assert(e.place());
  const auto placed = e.board.back().tile;
  assert(placed.template_index == 18);
  assert(placed.rotation == expected.rotation && placed.edges == expected.edges);
  // The brush keeps its canonical template shape for the next placement.
  assert(e.brush.edges == tile_definition(18).edges);

  e.river_snap = false;
  assert(e.preview().edges == tile_definition(18).edges);

  // Route cycling matches Normal's orient_river and keeps canonical edges intact.
  Creative cycle;
  cycle.start({});
  cycle.board = {{hex_neighbors[2], lake()}, {hex_neighbors[3], lake()}};
  cycle.select_slot(3);
  cycle.cursor = {};
  cycle.river_snap = true;
  Tile oracle = straight();
  orient_river(oracle, cycle.board, {}, 0);
  assert(cycle.preview().edges == oracle.edges && cycle.preview().rotation == oracle.rotation);

  cycle.rotate(-1);
  orient_river(oracle, cycle.board, {}, -1);
  assert(cycle.preview().edges == oracle.edges && cycle.preview().rotation == oracle.rotation);
  cycle.rotate(1);
  orient_river(oracle, cycle.board, {}, 1);
  assert(cycle.preview().edges == oracle.edges && cycle.preview().rotation == oracle.rotation);
  assert(cycle.brush.edges == tile_definition(18).edges);
  assert(cycle.brush.rotation == oracle.rotation);

  cycle.river_snap = false;
  assert(cycle.preview().edges == tile_definition(18).edges);
  assert(cycle.preview().rotation == oracle.rotation);

  // A new route updates untouched bank props together with the terrain.
  DecorationLayout banks;
  banks["GGRGGR"]={{"straight"}};
  banks["GGRGRG"]={{"bend"}};
  banks["GGRRGG"]={{"corner"}};
  Creative river;
  river.set_decoration_layout(&banks);
  river.start({});
  river.select_slot(3);
  assert(river.place() && river.objects.front().resource=="straight");
  river.board.push_back({hex_neighbors[2], lake()});
  river.board.push_back({hex_neighbors[3], lake()});
  river.river_snap=true;
  river.rotate(1);
  assert(!river.scenery_modified({}));
  river.undo();
  assert(river.objects.size()==1 && river.objects.front().resource=="straight");

  // Moving an already adapted river with snap off preserves its actual shape.
  Creative move;
  move.start({});
  move.board = {{hex_neighbors[2], lake()}, {hex_neighbors[3], lake()}};
  move.select_slot(3);
  move.cursor = {};
  move.river_snap = true;
  assert(move.place());
  const auto adapted = move.board.back().tile;
  assert(adapted.edges != tile_definition(18).edges);
  move.cursor = {};
  move.confirm(); // Pick up the tile at the origin.
  assert(move.panel == BuildPanel::Move);
  move.river_snap = false;
  move.cursor = {4, -2};
  assert(move.preview().edges == adapted.edges && move.preview().rotation == adapted.rotation);
  move.confirm();
  assert((move.panel == BuildPanel::Map && move.board.back().coord == HexCoord{4, -2}));
  assert(move.board.back().tile.edges == adapted.edges);
  move.undo();
  assert((move.board.back().coord == HexCoord{} && move.board.back().tile.edges == adapted.edges));

  // Rotating an existing river in place with snap on reuses orient_river.
  Creative rotate;
  rotate.start({});
  rotate.board = {{HexCoord{}, straight()},
                  {hex_neighbors[2], lake()}, {hex_neighbors[3], lake()}};
  rotate.cursor = {};
  rotate.river_snap = true;
  Tile before = rotate.board[0].tile;
  std::vector<PlacedTile> others{rotate.board[1], rotate.board[2]};
  orient_river(before, others, {}, 1);
  rotate.rotate(1);
  assert(rotate.board[0].tile.rotation == before.rotation);
  assert(same_outlets(rotate.board[0].tile, before));
  assert(rotate.board[0].tile.edges == before.edges);
  return 0;
}
