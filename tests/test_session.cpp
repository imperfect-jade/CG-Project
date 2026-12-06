#include "game/session.hpp"
#include <cassert>

int main() {
  TurnAward award{};
  award.edge_points = award.growth_points = 20;
  assert(!award.is_major_reward());
  for (int TurnAward::*field : {&TurnAward::compact_points, &TurnAward::milestone_tiles, &TurnAward::task_points}) {
    award.*field = 1;
    assert(award.is_major_reward());
    award.*field = 0;
  }
  GameSession game;
  game.new_game(12345678);
  assert(game.seed()==12345678&&game.board().size()==1);
  assert(game.draw_count()==2&&game.stock()==18&&game.remaining()==20);
  game.move_cursor(5);
  assert(!game.can_place()&&!game.place());
  game.move_cursor(2);
  game.rotate(1);
  assert(game.can_place()&&game.current()->rotation==1);
  assert(game.place()&&game.remaining()==19);
  int rewards=game.last_award().bonus_tiles+game.last_award().milestone_tiles;
  while(game.current()) {
    assert(game.can_place()&&game.place());
    rewards+=game.last_award().bonus_tiles+game.last_award().milestone_tiles;
  }
  assert(game.board().size()==std::size_t(21+rewards));
  assert(game.remaining()==0&&game.stock()==0&&!game.place());
}
