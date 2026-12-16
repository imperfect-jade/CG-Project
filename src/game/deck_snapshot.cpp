#include "game/deck_snapshot.hpp"

DeckSnapshot build_deck_snapshot(const std::vector<PlacedTile>& board) {
  DeckSnapshot snapshot;
  for (const auto& placed : board) {
    const int id = placed.tile.template_index;
    if (id >= 0 && id < deck_template_count) ++snapshot.counts[id];
  }
  return snapshot;
}
