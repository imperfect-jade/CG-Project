#include "game/rules.hpp"
#include <cassert>

namespace {
Tile mono(char t) { return {{t,t,t,t,t,t},0,0}; }
PlacedTile at(int q,int r,Tile t) { return {{q,r},t}; }
}
int main() {
  Tile grass=mono('G'),forest=mono('F');
  assert(score_placement({at(0,0,grass)},{1,0},grass).edge_points==10);
  assert(score_placement({at(0,0,grass)},{1,0},forest).total()==0);
  auto crit=score_placement({at(0,1,grass),at(-1,0,grass),at(1,-1,grass)},{0,0},grass);
  assert(crit.contacts==3&&crit.matches==3&&crit.total()==50);
  Tile anchor=forest; anchor.quest=Quest{QuestKind::Minimum,'F',4};
  std::vector<PlacedTile> b{at(0,0,anchor),at(1,0,forest),at(2,0,forest)};
  auto p=quest_progress(b,analyze_regions(b),0);
  assert(p.size==3&&p.remaining==1&&!p.complete&&!p.failed);
  auto f=evaluate_turn(b,{3,0},forest,{{3,0,0}},0);
  assert(f.quests[0].new_completion&&f.task_points==40&&f.task_tiles==2);
  assert(f.growth_points==15&&f.milestone_tiles==2);
  assert(f.total_points()==f.placement.total()+55);
  assert(completion_tiles(1)==2&&completion_tiles(2)==2);
  assert(completion_tiles(3)==3&&completion_tiles(5)==3);
  assert(completion_tiles(6)==4&&completion_tiles(10)==5);

  anchor.quest=Quest{QuestKind::Exact,'F',4};
  b={at(0,0,anchor),at(1,0,forest),at(2,0,forest),at(3,0,forest)};
  f=evaluate_turn(b,{4,0},forest,{{4,0,0}},0);
  assert(f.quests[0].status==QuestStatus::Failed&&f.task_points==0);

  Tile flagged=forest;
  flagged.quest=Quest{QuestKind::Minimum,'F',4,QuestStatus::Completed,true};
  Tile closed={{'F','G','G','G','G','G'},0,0};
  b={at(0,0,flagged)};
  f=evaluate_turn(b,{0,1},grass,{{1,0,0}},0);
  assert(f.quests[0].open_edges==5&&!f.quests[0].close_flag);

  // A one-sector forest has its sole outlet sealed by a grass shoreline.
  closed.quest=Quest{QuestKind::Minimum,'F',4,QuestStatus::Completed,true};
  b={at(0,0,closed)};
  f=evaluate_turn(b,{0,1},grass,{{1,0,0}},0);
  assert(f.quests[0].close_flag&&f.task_points==10&&f.task_tiles==2);

  Tile unfinished=closed;
  unfinished.quest=Quest{QuestKind::Minimum,'F',4};
  f=evaluate_turn({at(0,0,unfinished)},{0,1},grass,{{1,0,0}},0);
  assert(f.quests[0].status==QuestStatus::Failed);

  Tile flagged_forest=forest;
  flagged_forest.quest=Quest{QuestKind::Minimum,'F',4,QuestStatus::Completed,true};
  f=evaluate_turn({at(0,0,flagged_forest),at(2,0,flagged_forest)},
                  {1,0},forest,{{1,0,0}},0);
  assert(!f.quests[0].merged_flag&&f.quests[1].merged_flag);
  assert(f.completed_flags==0&&f.task_points==0);

  Tile left={{{'G','G','G','G','G','F'}},0,0};
  Tile right={{{'G','G','F','G','G','G'}},0,0};
  Tile bridge={{{'G','G','F','G','G','F'}},0,0};
  left.quest=right.quest=Quest{QuestKind::Minimum,'F',4,QuestStatus::Completed,true};
  f=evaluate_turn({at(0,0,left),at(2,0,right)},{1,0},bridge,{{1,0,0}},0);
  assert(f.completed_flags==1&&f.task_points==30&&f.task_tiles==2);
  assert(f.quests[0].close_flag&&f.quests[1].merged_flag);

  Tile second=forest;
  second.quest=Quest{QuestKind::Minimum,'F',4};
  anchor.quest=Quest{QuestKind::Minimum,'F',4};
  f=evaluate_turn({at(0,0,anchor),at(1,0,second),at(2,0,forest)},
                  {3,0},forest,{{3,0,0}},2);
  assert(f.completed_quests==2&&f.task_points==80);
  assert(f.task_tiles==6); // Completions 3 and 4 each earn three tiles.
}
