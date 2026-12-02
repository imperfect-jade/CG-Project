#include "game/session.hpp"
#include "game/rules.hpp"
#include <cassert>

int main() {
  GameSession game;
  game.new_game(12345678);
  int first_types=0;
  for(char terrain:{'F','W','V'}) {
    for(char sector:game.current()->edges)
      if(sector==terrain) {++first_types;break;}
  }
  game.rotate(4);
  const TurnForecast first=game.forecast();
  assert(first.growth_points==5*first_types);
  assert(game.place());
  assert(game.last_award().total_points()==first.total_points());
  assert(game.remaining()==19+first.milestone_tiles+first.task_tiles);

  GameSession repeat;
  repeat.new_game(12345678);
  repeat.rotate(4);
  assert(repeat.current()->template_index==game.board()[1].tile.template_index);
  assert(repeat.place());
  assert(repeat.score()==game.score());

  GameSession long_run;
  long_run.new_game(0);
  bool saw_quest=false;
  for(int turn=0;turn<80&&long_run.current();++turn) {
    const TurnForecast expected=long_run.forecast();
    int score=long_run.score(),remaining=long_run.remaining();
    saw_quest|=long_run.current()->quest.has_value()||
               (long_run.next()&&long_run.next()->quest.has_value());
    assert(long_run.place());
    const TurnAward& award=long_run.last_award();
    assert(award.total_points()==expected.total_points());
    assert(award.task_points==expected.task_points);
    assert(award.bonus_tiles==expected.task_tiles);
    assert(award.milestone_tiles==expected.milestone_tiles);
    assert(long_run.score()==score+expected.total_points());
    assert(long_run.remaining()==remaining-1+expected.task_tiles+expected.milestone_tiles);
  }
  assert(saw_quest);
}
