#include "game/session.hpp"

#include <cassert>

int main() {
  GameSession game;
  game.new_game(12345678);
  assert(game.seed() == 12345678);
  assert(game.board().size() == 1);
  assert((game.board()[0].tile.edges == std::array<char, 6>{'G','G','G','G','G','G'}));
  assert(game.current()->template_index == 11);
  assert(game.next()->template_index == 5);
  assert(game.draw_count() == 2 && game.stock() == 18 && game.remaining() == 20);
  assert((game.cursor() == HexCoord{1, 0}));

  game.move_cursor(5);
  assert(!game.can_place());
  assert(!game.place());
  assert(game.draw_count() == 2 && game.remaining() == 20);
  game.move_cursor(2);
  assert(game.can_place());
  game.rotate(1);
  assert(game.current()->rotation == 1);
  assert(game.place());
  assert(game.current()->template_index == 5);
  assert(game.next()->template_index == 3);
  assert(game.draw_count() == 3 && game.remaining() == 19);

  int reward_tiles = game.last_award().bonus_tiles;
  while (game.current()) {
    assert(game.can_place());
    assert(game.place());
    reward_tiles += game.last_award().bonus_tiles;
  }
  assert(game.board().size() == static_cast<std::size_t>(21 + reward_tiles));
  assert(game.remaining() == 0 && game.stock() == 0);
  assert(game.draw_count() == 20 + reward_tiles);
  assert(!game.place());

  GameSession repeat;
  repeat.new_game(12345678);
  assert(repeat.current()->template_index == 11 && repeat.next()->template_index == 5);
  GameSession zero;
  zero.new_game(0);
  assert(zero.remaining() == 20 && zero.current() && zero.next());
}
