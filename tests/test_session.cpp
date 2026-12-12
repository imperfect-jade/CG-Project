#include "game/session.hpp"
#include <cassert>
#include <string_view>

int main() {
  // Rule v5 opening draws, also usable for checking the art on either platform.
  GameSession opening;
  struct Opening { unsigned seed; std::string_view edges; };
  for (const Opening sample : {Opening{11, "GGWGGW"}, {41, "GGWGWG"}, {5, "GGWWGG"},
                               {4, "WWGGGG"}, {20, "WWWWGG"}, {14, "FFGGGG"},
                               {104, "VGGGGG"}, {29, "FFFVVG"}, {36, "WWWVVF"}}) {
    opening.new_game(sample.seed);
    const auto& edges = opening.current()->edges;
    assert(std::string_view(edges.data(), edges.size()) == sample.edges);
  }

  // Two rings may be explored, but only the first is placeable.
  GameSession edge;
  for (int d=0; d<6; ++d) {
    edge.new_game(1);
    edge.move_cursor(2); // centre
    edge.move_cursor(d);
    assert(edge.can_place());
    edge.move_cursor(d);
    const HexCoord limit=edge.cursor();
    assert(!edge.place());
    for (int i=0;i<64;++i) edge.move_cursor(d);
    assert(edge.cursor()==limit);
    edge.move_cursor((d+3)%6);
    assert(edge.place());
  }
  edge.new_game(1);
  assert(edge.place()); // east at (1,0), now the next legal site is (2,0).
  edge.move_cursor(5);
  edge.move_cursor(5);
  assert((edge.cursor()==HexCoord{3,0}));
  edge.new_game(1);
  for (int i=0;i<4;++i) edge.move_cursor(5);
  assert((edge.cursor()==HexCoord{2,0}));

  // Follow an L-shaped board, then try to cross its empty inside corner.
  edge.new_game(1);
  for (int i=0;i<5;++i) assert(edge.place());
  for (int i=0;i<5;++i) {
    edge.move_cursor(1);
    assert(edge.place());
  }
  for (int i=0;i<16;++i) edge.move_cursor(2);
  assert((edge.cursor()==HexCoord{3,5}));
  assert(!edge.can_place());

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
