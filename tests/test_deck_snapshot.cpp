#include "app/app_state.hpp"
#include "game/deck_snapshot.hpp"

#include <cassert>

int main() {
  assert(deck_snapshot_version == 1);
  const int landmark = base_template_count + static_cast<int>(Landmark::Watermill);
  Creative e;
  e.start({});
  const auto empty = e.deck_snapshot();
  assert(empty.empty() && !empty.playable() && empty.total() == 0);

  // Layout, rotation, river shape, quests and scene objects must not enter the deck.
  Tile rotated{tile_definition(0).edges, 0, 3, Quest{QuestKind::Minimum, 'G', 4}};
  Tile river{tile_definition(18).edges, 18, 2};
  river.edges = tile_definition(19).edges; // Adapted shape still uses template identity 18.
  Tile mill{tile_definition(landmark).edges, landmark, 5};
  e.board = {
      {{0, 0}, rotated},
      {{4, -2}, Tile{tile_definition(0).edges, 0}},
      {{-3, 1}, Tile{tile_definition(0).edges, 0}},
      {{2, 2}, river},
      {{-1, 4}, mill},
  };
  SceneObject primitive;
  primitive.id = 1;
  primitive.kind = ObjectKind::Primitive;
  primitive.resource = "primitive.cube";
  e.objects.push_back(primitive);
  assert(e.objects.size() == 1);

  const auto snapshot = e.deck_snapshot();
  assert(snapshot.playable() && snapshot.total() == 5);
  assert(snapshot.counts[0] == 3);
  assert(snapshot.counts[18] == 1);
  assert(snapshot.counts[landmark] == 1);
  assert(snapshot.counts[19] == 0);
  assert(snapshot.counts[2] == 0);

  DeckSnapshot expected;
  expected.counts[0] = 3;
  expected.counts[18] = 1;
  expected.counts[landmark] = 1;
  assert(snapshot == expected && !(snapshot != expected));

  // Editing the map updates the snapshot without mutating the previous one.
  e.board.pop_back();
  const auto fewer = e.deck_snapshot();
  assert(fewer.total() == 4 && fewer.counts[landmark] == 0);
  assert(snapshot.counts[landmark] == 1);
  e.board.clear();
  assert(!e.deck_snapshot().playable());
  return 0;
}
