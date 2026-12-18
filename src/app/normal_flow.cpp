#include "normal_flow.hpp"
#include <algorithm>
#include <chrono>

namespace fs=std::filesystem;

void NormalFlow::open_saves(const fs::path& folder) {
  folder_=folder;
  refresh();
}

ChallengeStats NormalFlow::stats(int world,std::uint32_t seed) const {
  ChallengeStats result;
  // Entries are newest first. Keep the earliest equal high score.
  for (const auto& s:saves_) {
    if (s.world!=world || !world) continue;
    if (!s.finished) { ++result.active; continue; }
    ++result.finished;
    if (!s.error.empty()) continue;
    if (s.score>=result.best) { result.best=s.score; result.best_seed=s.seed; }
    if (s.seed==seed) result.seed_best=std::max(result.seed_best,s.score);
  }
  return result;
}

bool NormalFlow::unlock(int world) {
  if (world<=0) return false;
  for (const auto& s:saves_) if (s.world==world) {
    std::error_code ec;
    fs::remove(s.path,ec);
    if (ec) { refresh(); return false; }
  }
  return refresh() && !stats(world).locked();
}

bool NormalFlow::refresh() {
  std::error_code ec;
  auto list=NormalSave::list(folder_,ec);
  if (ec) { message_=U"无法读取存档目录"; return false; }
  saves_=std::move(list);
  selected_=std::min(selected_,std::max(0,int(saves_.size())-1));
  return true;
}

bool NormalFlow::can_continue() const {
  return std::any_of(saves_.begin(),saves_.end(),[](const auto& s){
    return !s.finished && s.error.empty();
  });
}

bool NormalFlow::save() {
  if (folder_.empty()) return false;
  auto path=slot_;
  if (path.empty()) {
    auto id=std::chrono::system_clock::now().time_since_epoch().count();
    std::error_code ec;
    do { path=folder_/(std::to_string(id++)+".hh"); } while (fs::exists(path,ec));
  }
  if (!NormalSave::write(path,*game_,camera_)) { message_=U"保存失败"; return false; }
  slot_=path;
  mark_saved();
  message_=U"已保存";
  refresh();
  return true;
}

void NormalFlow::load(int index) {
  const auto& entry=saves_[index];
  GameSession restored;
  Camera view;
  const auto key=entry.path.stem().string();
  const auto counted=counted_.find(key);
  message_=NormalSave::read(entry.path,restored,view,profile_,counted==counted_.end()?0:counted->second);
  if (!message_.empty()) { page_=NormalPage::Saves; selected_=index; return; }
  game_=std::move(restored);
  slot_=entry.path;
  camera_=view;
  mark_saved();
  notice_index_=game_->discoveries().size();
  notice_time_=0;
  page_=game_->current()?NormalPage::Playing:NormalPage::Review;
}

void NormalFlow::select_save(int step) {
  if (prompt_!=Prompt::None || saves_.empty()) return;
  const int n=int(saves_.size());
  selected_=(selected_+step+n)%n;
  message_={};
}

void NormalFlow::request_delete() {
  if (page_==NormalPage::Saves && !saves_.empty() && prompt_==Prompt::None) {
    prompt_=Prompt::Delete;
    message_={};
  }
}

void NormalFlow::confirm_save() {
  if (saves_.empty()) return;
  const auto& entry=saves_[selected_];
  if (prompt_==Prompt::Delete) {
    prompt_=Prompt::None;
    std::error_code ec;
    if (!fs::remove(entry.path,ec)) { message_=U"删除失败"; return; }
    if (!entry.world && counted_.erase(entry.path.stem().string()) && !profile_path_.empty())
      profile_error_=!save_profile(profile_path_,profile_,&counted_);
    message_={};
    refresh();
    entry_selection_=entry_count()-1;
  } else if (!entry.error.empty()) message_=entry.error;
  else load(selected_);
}

void NormalFlow::open_profile(const std::filesystem::path& path) {
  profile_error_ = !load_profile(path,profile_,&counted_);
  // A damaged file must not be overwritten by an empty profile.
  if (!profile_error_) profile_path_ = path;
}

const LandmarkDefinition* NormalFlow::notice() const {
  if (!game_ || notice_index_ >= game_->discoveries().size()) return nullptr;
  return &definition(game_->discoveries()[notice_index_]);
}

void NormalFlow::advance_notice(float seconds) {
  if (!notice()) return;
  notice_time_ += seconds;
  if (notice_time_ >= 2.f) {
    ++notice_index_;
    notice_time_ = 0;
  }
}

void NormalFlow::enter() {
  game_.reset();
  slot_.clear();
  dirty_=false;
  prompt_=Prompt::None;
  message_={};
  page_ = NormalPage::Entry;
  entry_selection_ = 0;
}

void NormalFlow::entry_move(int steps) {
  const int count = entry_count();
  entry_selection_ = (entry_selection_ + steps + count) % count;
}

void NormalFlow::entry_confirm(std::uint32_t auto_seed) {
  const int choice = entry_selection_ - (can_continue() ? 1 : 0);
  if (choice < 0) {
    for (int i=0;i<int(saves_.size());++i)
      if (!saves_[i].finished && saves_[i].error.empty()) { load(i); break; }
  } else if (choice==2) {
    selected_=0;
    page_=NormalPage::Saves;
  } else if (choice == 0) {
    start_game(auto_seed);
  } else {
    seed_digits_ = {};
    seed_digit_index_ = 0;
    page_ = NormalPage::SeedEntry;
  }
}

std::string NormalFlow::seed_text() const {
  std::string text;
  for (int digit : seed_digits_) text.push_back(static_cast<char>('0' + digit));
  return text;
}

void NormalFlow::seed_move_digit(int steps) {
  seed_digit_index_ = (seed_digit_index_ + steps + 8) % 8;
}

void NormalFlow::seed_change_digit(int steps) {
  seed_digits_[seed_digit_index_] = (seed_digits_[seed_digit_index_] + steps + 10) % 10;
}

void NormalFlow::seed_confirm() {
  std::uint32_t seed=0;
  for (int digit : seed_digits_) seed=seed*10+digit;
  start_game(seed);
}

void NormalFlow::start_game(std::uint32_t seed) {
  camera_={};
  dirty_=true;
  game_.emplace();
  game_->new_game(seed,profile_);
  notice_index_ = 0;
  notice_time_ = 0;
  page_ = NormalPage::Playing;
}

void NormalFlow::pause_move(int steps) {
  int& row=asking()?choice_:pause_selection_;
  row=(row+steps+3)%3;
}

bool NormalFlow::pause_confirm() {
  if (asking()) {
    if (choice_==2) { back(); return false; }
    if (choice_==0 && !save()) return false;
  } else if (pause_selection_==0) {
    page_=NormalPage::Playing;
    return false;
  } else if (pause_selection_==1) {
    save();
    return false;
  } else if (dirty_) {
    prompt_=Prompt::Menu;
    choice_=0;
    message_={};
    return false;
  }
  enter();
  return true;
}

void NormalFlow::mark_saved() {
  dirty_=false;
  saved_camera_=camera_;
  saved_cursor_=game_->cursor();
  saved_rotation_=game_->current() ? game_->current()->rotation : 0;
  saved_highlight_=game_->highlight_tasks();
}

void NormalFlow::capture_view(const Camera& camera) {
  camera_=camera;
  dirty_=dirty_ || camera.target!=saved_camera_.target || camera.distance!=saved_camera_.distance ||
         camera.azimuth!=saved_camera_.azimuth || !(game_->cursor()==saved_cursor_) ||
         game_->current()->rotation!=saved_rotation_ || game_->highlight_tasks()!=saved_highlight_;
}

void NormalFlow::back(const Camera& camera) {
  if (asking()) { prompt_=Prompt::None; message_={}; return; }
  if (page_==NormalPage::Review) {
    game_.reset();
    page_=NormalPage::Saves;
    return;
  }
  if (page_==NormalPage::Saves) {
    if (prompt_!=Prompt::None) prompt_=Prompt::None;
    else { enter(); entry_selection_=entry_count()-1; }
    return;
  }
  if (page_ == NormalPage::Finished) {
    enter();
  } else if (page_ == NormalPage::SeedEntry) enter();
  else if (page_ == NormalPage::Playing) {
    capture_view(camera);
    message_={};
    page_ = NormalPage::Paused;
    pause_selection_ = 0;
  } else if (page_ == NormalPage::Paused) page_ = NormalPage::Playing;
}

bool NormalFlow::place(const Camera& camera) {
  if (page_!=NormalPage::Playing) return false;
  const auto before=game_->discoveries().size();
  if (!game_->place()) return false;
  camera_=camera;
  dirty_=true;
  const bool saved=(!game_->current() || before!=game_->discoveries().size()) && save();
  if (game_->world()) {
    if (!game_->current()) page_=NormalPage::Finished;
    return true;
  }
  if (!slot_.empty()) {
    const auto key=slot_.stem().string();
    auto& turn=counted_[key];
    turn=std::max(turn,int(game_->board().size()-1));
    if (!game_->current() && saved) counted_.erase(key);
  }
  profile_ = game_->profile();
  if (!profile_path_.empty()) profile_error_ = !save_profile(profile_path_,profile_,&counted_);
  if (!game_->current()) page_ = NormalPage::Finished;
  return true;
}
