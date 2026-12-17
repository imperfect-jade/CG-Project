#include "app/normal_flow.hpp"
#include <cassert>
#include <chrono>
#include <fstream>

namespace fs=std::filesystem;
int main() {
  const auto folder=fs::temp_directory_path()/("hexhaven-test-"+std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directory(folder);
  const auto profile=folder/"player.profile";
  auto open=[&] {
    NormalFlow f;
    f.open_profile(profile);
    f.open_saves(folder);
    f.enter();
    return f;
  };
  Camera camera{{1.f,0,-.27f},.36f,4.5f};
  auto save=[&](NormalFlow& f) {
    f.back(camera);
    f.pause_move(1);
    assert(!f.pause_confirm() && f.message()==U"已保存");
    f.back();
  };
  auto list=[](NormalFlow& f) {
    f.enter();
    f.entry_move(-1);
    f.entry_confirm(0);
    assert(f.page()==NormalPage::Saves);
  };
  auto f=open();
  f.entry_confirm(2);
  save(f);
  const auto original=f.saves()[0].path;
  for (int i=0;i<7;++i) assert(f.place());
  f.game()->rotate(1);
  f.game()->toggle_task_highlight();
  save(f);
  assert(f.saves().size()==1 && f.saves()[0].path==original);
  auto restart=open();
  restart.entry_confirm(0);
  assert(restart.camera().target==camera.target && restart.camera().azimuth==camera.azimuth &&
         restart.camera().distance==camera.distance && restart.game()->highlight_tasks());
  for (int i=0;i<8;++i) {
    assert(restart.place() && f.place());
    assert(restart.game()->score()==f.game()->score() && restart.game()->remaining()==f.game()->remaining());
    assert(restart.game()->current()->edges==f.game()->current()->edges);
  }
  auto replay=open();
  replay.entry_confirm(0);
  for (int i=0;i<8;++i) assert(replay.place());
  assert(replay.profile().placements==15 && replay.profile().quests==f.profile().quests);
  assert(replay.place() && replay.profile().placements==16);
  replay.enter();
  replay.entry_move(1);
  replay.entry_confirm(2);
  replay.move_choice(1);
  replay.resolve();
  save(replay);
  assert(replay.saves().size()==2);
  assert(replay.place());
  list(replay);
  replay.confirm_save();
  assert(replay.prompt()==NormalFlow::Prompt::Load);
  replay.back();
  replay.request_delete();
  replay.back();
  assert(replay.saves().size()==2);
  replay.request_delete();
  replay.confirm_save();
  assert(replay.saves().size()==1);
  replay.confirm_save();
  replay.move_choice(1);
  replay.resolve();
  while (replay.page()==NormalPage::Playing) assert(replay.place());
  assert(replay.saves().size()==1 && replay.saves()[0].finished);
  auto archive=open();
  assert(!archive.can_continue());
  archive.entry_confirm(111);
  list(archive);
  archive.confirm_save();
  assert(archive.page()==NormalPage::Review && !archive.place() && !archive.game()->current());
  archive.back();
  archive.back();
  assert(archive.game()->seed()==111);
  archive.enter();
  archive.entry_confirm(0);
  while (archive.page()==NormalPage::Playing) assert(archive.place());
  assert(archive.saves().size()==2);

  PlayerProfile p;
  p.placements=199; p.forests=99;
  assert(save_profile(profile,p));
  auto unlock=open();
  unlock.entry_confirm(2);
  assert(unlock.place(camera) && unlock.saves().size()==3);
  auto restored=open();
  restored.entry_confirm(0);
  assert(!restored.notice() && restored.game()->discoveries().size()==2);
  assert(restored.game()->opening_profile().unlocked.none());
  assert(restored.game()->current()->template_index==base_template_count+int(Landmark::Camp));
  assert(restored.game()->next()->template_index==base_template_count+int(Landmark::BearDen));
  for (int i=0;i<2;++i) assert(restored.place() && unlock.place());
  assert(restored.game()->current()->edges==unlock.game()->current()->edges);
  auto clean=open();
  assert(clean.can_continue());
  list(clean);
  while (clean.saves()[clean.selected()].finished) clean.select_save(1);
  clean.request_delete();
  clean.confirm_save();
  assert(!clean.can_continue() && clean.entry_selection()==clean.entry_count()-1);
  clean.back();
  assert(clean.page()==NormalPage::Entry);
  auto quit=open();
  quit.entry_confirm(42);
  quit.back(camera);
  quit.pause_move(2);
  assert(!quit.pause_confirm() && quit.prompt()==NormalFlow::Prompt::Menu);
  quit.cancel();
  assert(quit.page()==NormalPage::Paused && !quit.pause_confirm());
  assert(quit.resolve()==NormalFlow::Prompt::Menu && quit.request_quit(camera));
  quit.entry_confirm(0);
  assert(quit.place(camera));
  assert(!quit.request_quit(camera));
  quit.move_choice(-1);
  assert(quit.resolve()==NormalFlow::Prompt::None && quit.page()==NormalPage::Playing);
  assert(!quit.request_quit(camera) && quit.resolve()==NormalFlow::Prompt::Quit);
  auto reopened=open();
  reopened.entry_confirm(0);
  assert(reopened.game()->seed()==42 && reopened.game()->board().size()==2);
  assert(reopened.request_quit(camera));
  reopened.game()->rotate(1);
  assert(!reopened.request_quit(camera));
  reopened.move_choice(1);
  assert(reopened.resolve()==NormalFlow::Prompt::Quit);
  const auto bad=folder/"bad.hh";
  std::ofstream(bad)<<"HEX-NORMAL-1 999\n";
  assert(NormalSave::read(bad,*restored.game(),camera,p)==U"规则版本不匹配");
  std::ofstream(bad)<<"HEX-NORMAL-1 6 1 0 0 0\n";
  assert(!NormalSave::read(bad,*restored.game(),camera,p).empty() && restored.game()->seed()==2);
  fs::remove_all(folder);
}
