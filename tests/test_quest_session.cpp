#include "game/session.hpp"

#include <cassert>

namespace {
int active(const GameSession& game) {
  int count = 0;
  for (const PlacedTile& placed : game.board())
    if (placed.tile.quest && !placed.tile.quest->completed) ++count;
  if (game.current() && game.current()->quest) ++count;
  if (game.next() && game.next()->quest) ++count;
  return count;
}
}

int main() {
  GameSession scored;
  scored.new_game(12345678);
  scored.rotate(4); // Original edge 0 faces the all-grass center.
  assert(scored.place());
  assert(scored.score() == 10);
  assert(scored.last_award().edge_points == 10);
  assert(scored.last_award().compact_points == 0);

  GameSession game;
  game.new_game(12345678);
  for (int i = 0; i < 3; ++i) assert(game.place());
  assert(game.draw_count() == 5 && game.next()->quest);
  assert(active(game) == 1);
  const Tile preview = *game.next();
  const int score_before_mark = game.score();
  game.toggle_task_highlight();
  assert(game.highlight_tasks() && game.score() == score_before_mark);
  assert(game.draw_count() == 5 && game.next()->template_index == preview.template_index);
  game.toggle_task_highlight();
  assert(!game.highlight_tasks());
  game.move_cursor(2); // Occupied cell.
  assert(!game.can_place() && !game.place());
  assert(game.draw_count() == 5 && game.next()->template_index == preview.template_index);
  assert(game.next()->quest->kind == preview.quest->kind);
  game.move_cursor(5);
  assert(game.place());
  assert(game.current()->template_index == preview.template_index);
  assert(game.current()->quest->terrain == preview.quest->terrain);
  assert(game.next());
  const int reserved_index = game.next()->template_index;
  bool reserved_target = false;
  for (char sector : game.next()->edges)
    if (sector == preview.quest->terrain) reserved_target = true;
  assert(reserved_target);

  for (int i = 0; i < 12 && game.current(); ++i) {
    assert(active(game) <= 2);
    assert(game.can_place() && game.place());
  }
  assert(active(game) <= 2);

  GameSession repeat;
  repeat.new_game(12345678);
  for (int i = 0; i < 4; ++i) assert(repeat.place());
  assert(repeat.current()->quest->kind == preview.quest->kind);
  assert(repeat.current()->quest->terrain == preview.quest->terrain);
  assert(repeat.next()->template_index == reserved_index);

  GameSession shared;
  shared.new_game(0);
  while (shared.draw_count() < 10) assert(shared.place());
  assert(active(shared) == 2 && shared.next()->quest);
  assert(shared.place());
  assert(shared.next()->template_index == 7); // FFFWWW supports both F and W tasks.

  GameSession demo;
  demo.new_game(1);
  for (int turn = 0; turn < 8; ++turn) assert(demo.place());
  assert(demo.score() == 90 && demo.remaining() == 15);
  assert(demo.last_award().task_points == 50 && demo.last_award().bonus_tiles == 3);

  GameSession last_tile_reward;
  last_tile_reward.new_game(1755);
  bool replenished_at_end = false;
  while (last_tile_reward.current()) {
    const int before = last_tile_reward.remaining();
    assert(last_tile_reward.place());
    if (before == 1 && last_tile_reward.last_award().bonus_tiles == 3) {
      assert(last_tile_reward.remaining() == 3);
      assert(last_tile_reward.current() && last_tile_reward.next());
      replenished_at_end = true;
      break;
    }
  }
  assert(replenished_at_end && last_tile_reward.draw_count() == 40);
}
