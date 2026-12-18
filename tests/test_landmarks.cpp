#include "app/normal_flow.hpp"
#include "game/rules.hpp"
#include "io/player_profile.hpp"
#include "scene/decoration.hpp"
#include <cassert>
#include <fstream>
#include <set>

int main() {
  // Find a forest opening so the same move can complete two cumulative goals.
  GameSession g;
  unsigned seed = 0;
  do {
    g.new_game(++seed);
  } while (std::string_view(g.current()->edges.data(),6).find('F')==std::string_view::npos);
  const auto original = *g.next();
  PlayerProfile profile;
  profile.placements=199;
  profile.forests=99;
  g.new_game(seed,profile);
  g.move_cursor(5);
  assert(!g.place() && g.profile().placements==199);
  g.move_cursor(2);
  g.forecast();
  assert(g.discoveries().empty());
  assert(g.place());
  assert(g.profile().placements==200 && g.profile().forests==100);
  assert(g.opening_profile().unlocked.none());
  assert(g.discoveries()==std::vector<Landmark>({Landmark::Camp,Landmark::BearDen}));
  assert(g.draw_count()==2 && g.remaining()==21);
  assert(g.current()->landmark_id()==std::string("landmark.camp"));
  assert(g.next()->landmark_id()==std::string("landmark.bear_den"));
  assert(g.place() && g.next()->edges==original.edges && g.draw_count()==2);
  assert(g.place() && g.current()->edges==original.edges && g.draw_count()==3);
  assert(g.discoveries().size()==2);

  // A guaranteed tile must not replace or regenerate a pending quest.
  GameSession baseline;
  baseline.new_game(1);
  while (baseline.next() && !baseline.next()->quest) assert(baseline.place());
  assert(baseline.next() && baseline.next()->quest);
  const Tile quest = *baseline.next();
  PlayerProfile due;
  due.placements = 200 - static_cast<int>(baseline.board().size());
  g.new_game(1,due);
  while (g.board().size() < baseline.board().size()) assert(g.place());
  assert(g.place() && g.next()->quest && g.next()->edges==quest.edges);
  assert(g.next()->quest->target==quest.quest->target && g.next()->quest->kind==quest.quest->kind);
  assert(g.draw_count()==baseline.draw_count());
  assert(g.place() && g.current()->quest && g.current()->quest->terrain==quest.quest->terrain);

  const auto path=std::filesystem::current_path()/"landmarks-test.profile";
  assert(save_profile(path,profile));
  NormalFlow flow;
  flow.open_profile(path);
  flow.entry_confirm(0);
  flow.entry_confirm(seed);
  assert(flow.place() && !flow.profile_error());
  assert(flow.notice()->name==U"旅行者营地");
  flow.advance_notice(2);
  assert(flow.notice()->name==U"熊的栖息地");
  flow.advance_notice(2);
  assert(!flow.notice());
  NormalFlow restart;
  restart.open_profile(path);
  restart.entry_confirm(0);
  restart.entry_confirm(seed);
  assert(restart.game()->opening_profile().unlocked==flow.game()->profile().unlocked);
  assert(restart.place() && !restart.notice());
  PlayerProfile saved;
  assert(load_profile(path,saved) && saved.placements==201);
  while (restart.page()==NormalPage::Playing) assert(restart.place());
  restart.back();
  assert(restart.entry_count()==3 && !restart.game());
  restart.entry_confirm(0);
  restart.entry_confirm(seed);
  assert(restart.game()->opening_profile().placements>201);
  std::ofstream(path)<<"HEXHAVEN-1\n0 0 0 1\n";
  assert(!load_profile(path,saved) && saved.placements==201);
  std::filesystem::remove(path);

  PlayerProfile all;
  all.unlocked.set();
  std::set<std::string> seen;
  for (unsigned i=0; i<2000; ++i) {
    g.new_game(i);
    assert(!*g.current()->landmark_id() && !*g.next()->landmark_id());
    g.new_game(i,all);
    if (!*g.current()->landmark_id()) continue;
    const std::string id=g.current()->landmark_id();
    seen.insert(id);
    g.rotate(1);
    assert(decoration_pose(*g.current(),id).key.find(id)==0);
    assert(g.place() && g.board().back().tile.landmark_id()==id);
    assert(g.discoveries().empty());
  }
  assert(seen.size()==landmarks.size());

  // The last normal tile can earn a reward even without a preview.
  GameSession plain;
  plain.new_game(12345678);
  while (plain.current()) assert(plain.place());
  const int turns = int(plain.board().size())-1;
  PlayerProfile tail;
  tail.placements = 200-turns;
  g.new_game(12345678,tail);
  for (int i=0;i<turns;++i) assert(g.place());
  assert(g.current() && !g.next() && g.remaining()==1 && g.stock()==0);
  assert(g.discoveries()==std::vector<Landmark>{Landmark::Camp});
  assert(g.draw_count()==plain.draw_count());
  assert(g.place() && !g.current());

  // A lake connects the two runs but does not itself count as a river.
  std::vector<PlacedTile> board;
  for (int i=0; i<11; ++i) {
    const int index=i==5 ? 2 : 18;
    board.push_back({{i,0},{tile_templates[index].edges,index}});
  }
  auto regions=analyze_regions(board);
  assert(regions.regions[regions.region_for(0,'W')].rivers==10);
  Achievements mill;
  mill.record(regions,0,false);
  assert(mill.profile.has(Landmark::Watermill));
  board.erase(board.begin()+5);
  regions=analyze_regions(board);
  assert(regions.regions[regions.region_for(0,'W')].rivers==5);
  Achievements split;
  split.record(regions,0,false);
  assert(!split.profile.has(Landmark::Watermill));

  for (auto id : {Landmark::TownHall, Landmark::Treehouse, Landmark::Lighthouse}) {
    Achievements run;
    const int index = id==Landmark::TownHall ? 3 : id==Landmark::Treehouse ? 1 : 2;
    board.clear();
    for (int n=1; n<=definition(id).target+1; ++n) {
      board.push_back({{n,0},{tile_templates[index].edges,index}});
      run.record(analyze_regions(board),0,false);
      assert(run.profile.has(id)==(n>=definition(id).target));
    }
    assert(run.discoveries.size()==1);
  }

  Achievements multi;
  multi.profile.placements=199;
  multi.profile.quests=49;
  multi.perfects=9;
  multi.record(analyze_regions({{{0,0},{tile_templates[0].edges,0}}}),1,true);
  assert(multi.discoveries==std::vector<Landmark>({Landmark::Castle,Landmark::Church,Landmark::Camp}));
}
