#include "game/rules.hpp"
#include "game/river.hpp"
#include "game/tile_templates.hpp"
#include <cassert>
#include <set>

namespace {
Tile tile(int index) { return {tile_templates[index].edges, index}; }

std::set<int> outlets(const Tile& river) {
  std::set<int> result;
  for (int i = 0; i < 6; ++i)
    if (river.edge(i) == 'W') result.insert(i);
  return result;
}

void switch_lakes() {
  Tile straight = tile(18);
  std::vector<PlacedTile> board{{hex_neighbors[2], straight},
                                {hex_neighbors[0], tile(2)}, {hex_neighbors[4], tile(2)}};
  orient_river(straight, board, {}, 0);
  assert(outlets(straight) == std::set<int>({0, 2}));
  const auto preview = score_placement(board, {}, straight);
  assert(preview.lake_mouths[0] && !preview.lake_mouths[2] && !preview.lake_mouths[4]);
  orient_river(straight, board, {}, -1);
  assert(outlets(straight) == std::set<int>({2, 4}));
  orient_river(straight, board, {}, 1);
  assert(outlets(straight) == std::set<int>({0, 2}));
  Tile bend = tile(19);
  orient_river(bend, board, {}, 0);
  assert(outlets(bend) == std::set<int>({2, 4}));

  // The grass side of a rotated bay cannot attract a river.
  board = {{hex_neighbors[0], tile(12)}};
  orient_river(straight, board, {}, 0);
  assert(outlets(straight) == std::set<int>({2, 5}));
  board[0].tile.rotation = 3;
  orient_river(straight, board, {}, 0);
  assert(outlets(straight) == std::set<int>({0, 3}));
  board.push_back({{}, straight});
  assert(score_placement(board, board[0].coord, board[0].tile).lake_mouths[3]);
}

void shared_lake() {
  Tile river = tile(20);
  const std::vector<PlacedTile> board{{hex_neighbors[2], tile(2)}, {hex_neighbors[3], tile(2)}};
  orient_river(river, board, {}, 0);
  river.quest = Quest{QuestKind::Exact, 'W', 3};
  const auto result = evaluate_turn(board, {}, river, {}, 0);
  assert(result.placement.matches == 2 && result.growth_points == 10);
  assert(result.completed_quests == 1 && result.task_points == 45);
  assert(result.quests[0].open_edges == 8);
}

void continue_bends() {
  GameSession game;
  game.new_game(15086);
  assert(game.place());
  const Tile first = game.board()[1].tile;
  game.move_cursor(3);
  game.rotate(-3);
  assert(outlets(*game.current()) == std::set<int>({1, 5}));
  assert(game.forecast().placement.matches == 1);
  assert(game.place());
  assert(game.forecast().placement.lake_mouths[2]);
  assert(game.place());
  assert(game.board()[1].tile.edges == first.edges);
  assert(analyze_regions(game.board()).max_size('W') == 3);
}

void route_cycle() {
  std::vector<PlacedTile> board;
  for (int d : {0, 2, 5}) board.push_back({hex_neighbors[d], tile(2)});
  board.push_back({hex_neighbors[1], tile(0)});
  Tile river = tile(18);
  orient_river(river, board, {}, 0);
  const auto first = outlets(river);
  std::set<std::set<int>> visited;
  // Three bridges, plus either empty exit from any of the three lakes.
  for (int i = 0; i < 9; ++i) {
    const auto route = outlets(river);
    assert(!route.count(1) && visited.insert(route).second);
    orient_river(river, board, {}, -1);
    orient_river(river, board, {}, 1);
    assert(route == outlets(river));
    orient_river(river, board, {}, -1);
  }
  assert(outlets(river) == first);
}

void bridge_or_extend() {
  GameSession game;
  game.new_game(11002);
  assert(game.current()->template_index == 2 && game.next()->template_index == 2);
  assert(game.place());
  game.move_cursor(2);
  game.move_cursor(3);
  game.move_cursor(2);
  assert(game.place());
  assert((game.cursor() == HexCoord{1, -1}));
  assert(game.current()->template_index == 18);
  const auto bridge = game.forecast();
  assert(bridge.placement.matches == 3 && bridge.total_points() == 60);
  const auto original = game.current()->edges;
  game.rotate(-1);
  assert(game.forecast().placement.matches == 2);
  game.rotate(1);
  assert(game.current()->edges == original);
  assert(game.forecast().total_points() == bridge.total_points());

  const auto draws = game.draw_count();
  const auto next = game.next()->edges;
  game.rotate(-1);
  game.move_cursor(5);
  game.move_cursor(2);
  assert(game.forecast().total_points() == bridge.total_points());
  assert(game.draw_count() == draws && next == game.next()->edges);
  game.rotate(-1);
  const Tile chosen = *game.current();
  const auto predicted = game.forecast();
  assert(game.place());
  assert(game.board().back().tile.edges == chosen.edges);
  assert(game.board().back().tile.rotation == chosen.rotation);
  assert(game.last_award().total_points() == predicted.total_points());
  assert(analyze_regions(game.board()).max_size('W') == 2);
}
}

int main() {
  bridge_or_extend();
  assert(normal_rules_version == 5);
  switch_lakes();
  shared_lake();
  continue_bends();
  route_cycle();
}
