#include "game/rules.hpp"

#include <cassert>

namespace {
Tile mono(char terrain, int rotation = 0) {
  return {{terrain, terrain, terrain, terrain, terrain, terrain}, 0, rotation};
}
PlacedTile at(int q, int r, Tile tile) { return {{q, r}, tile}; }
}

int main() {
  const Tile grass = mono('G');
  const Tile forest = mono('F');
  const std::vector<PlacedTile> one{at(0, 0, grass)};
  assert(score_placement(one, {1, 0}, grass).edge_points == 10);
  assert(score_placement(one, {1, 0}, forest).total() == 0);

  const std::vector<PlacedTile> three_mixed{
      at(0, 1, grass), at(-1, 0, grass), at(1, -1, forest)};
  const auto mixed = score_placement(three_mixed, {0, 0}, grass);
  assert(mixed.contacts == 3 && mixed.matches == 2);
  assert(mixed.edges[0] == 1 && mixed.edges[2] == 1 && mixed.edges[4] == -1);
  assert(mixed.edge_points == 20 && mixed.compact_points == 0);
  const std::vector<PlacedTile> three_grass{
      at(0, 1, grass), at(-1, 0, grass), at(1, -1, grass)};
  const auto compact = score_placement(three_grass, {0, 0}, grass);
  assert(compact.contacts == 3 && compact.matches == 3 && compact.total() == 50);

  Tile rotated = {{'F', 'G', 'G', 'G', 'G', 'G'}, 0, 1};
  assert(score_placement({at(1, 0, forest)}, {0, 0}, rotated).edge_points == 10);
  rotated.rotation = 0;
  assert(score_placement({at(1, 0, forest)}, {0, 0}, rotated).edge_points == 0);

  Tile anchor = forest;
  anchor.quest = Quest{QuestKind::Connection, 'F', LayoutShape::Line, false};
  std::vector<PlacedTile> connected{at(0, 0, anchor), at(1, 0, forest),
                                    at(0, 1, forest), at(1, 1, forest)};
  assert(quest_progress(connected, 0).current == 4);
  assert(quest_progress(connected, 0).complete);
  connected.back().tile = grass;
  assert(quest_progress(connected, 0).current == 3);
  assert(!quest_progress(connected, 0).complete);

  anchor.quest = Quest{QuestKind::Layout, 'F', LayoutShape::Line, false};
  std::vector<PlacedTile> line{at(0, 0, anchor), at(1, 0, forest), at(2, 0, forest)};
  assert(quest_progress(line, 0).complete);
  std::vector<PlacedTile> middle{at(0, 0, forest), at(1, 0, anchor), at(2, 0, forest)};
  assert(quest_progress(middle, 1).complete);
  line.back().tile = grass;
  assert(!quest_progress(line, 0).complete);
  anchor.quest->shape = LayoutShape::Triangle;
  std::vector<PlacedTile> triangle{at(0, 0, anchor), at(0, 1, forest), at(-1, 1, forest)};
  assert(quest_progress(triangle, 0).complete);
  triangle.back().tile = grass;
  assert(!quest_progress(triangle, 0).complete);

  anchor.quest = Quest{QuestKind::Ring, 'F', LayoutShape::Line, false};
  std::vector<PlacedTile> ring{at(0, 0, anchor)};
  constexpr HexCoord around[6] = {{0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}, {1, 0}};
  for (int i = 0; i < 6; ++i) {
    const int rotation = (7 - i) % 6;
    ring.push_back(at(around[i].q, around[i].r,
                      {{{'G','G','G','F','F','F'}}, 4, rotation}));
  }
  assert(quest_progress(ring, 0).current == 6 && quest_progress(ring, 0).complete);
  auto wrong_outer = ring;
  wrong_outer[1].tile.edges[0] = 'F';
  assert(!quest_progress(wrong_outer, 0).complete);
  auto wrong_inner = ring;
  wrong_inner[1].tile.edges[4] = 'G';
  assert(!quest_progress(wrong_inner, 0).complete);
  auto wrong_seam = ring;
  wrong_seam[1].tile.edges[3] = 'G';
  assert(!quest_progress(wrong_seam, 0).complete);
  auto missing = ring;
  missing.pop_back();
  assert(!quest_progress(missing, 0).complete);
  auto wrong_anchor = ring;
  wrong_anchor[0].tile.edges[0] = 'G';
  assert(!quest_progress(wrong_anchor, 0).complete);

  const auto ring_reward = resolve_quests(ring);
  assert(ring_reward.points == 100 && ring_reward.tiles == 5 && ring_reward.completed == 1);
  assert(resolve_quests(ring).completed == 0);

  anchor.quest = Quest{QuestKind::Connection, 'F', LayoutShape::Line, false};
  Tile second = forest;
  second.quest = anchor.quest;
  std::vector<PlacedTile> two{at(0, 0, anchor), at(1, 0, second),
                              at(0, 1, forest), at(1, 1, forest)};
  const auto double_reward = resolve_quests(two);
  assert(double_reward.points == 100 && double_reward.tiles == 6 && double_reward.completed == 2);
  assert(resolve_quests(two).points == 0);
}
