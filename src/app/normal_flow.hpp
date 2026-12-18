#pragma once
#include "guide.hpp"

#include "io/normal_save.hpp"
#include "io/creative_map.hpp"
#include "io/player_profile.hpp"

#include <array>
#include <filesystem>
#include <cstdint>
#include <optional>
#include <string>

enum class NormalPage { Entry, NewGame, Maps, Detail, SeedEntry, Playing, Paused, Finished, Saves, Review };

struct ChallengeStats {
  int active=0, finished=0, best=-1, seed_best=-1;
  std::uint32_t best_seed=0;
  bool locked() const { return active || finished; }
};

class NormalFlow {
 public:
  Guidebook book;
  ChallengeStats stats(int world,std::uint32_t seed=0) const;
  bool unlock(int world);
  void open_saves(const std::filesystem::path& folder);
  void open_profile(const std::filesystem::path& path);
  const PlayerProfile& profile() const { return profile_; }
  bool profile_error() const { return profile_error_; }
  void advance_notice(float seconds);
  const LandmarkDefinition* notice() const;
  void enter();
  NormalPage page() const { return page_; }
  bool choosing_game() const {
    return page_==NormalPage::NewGame || page_==NormalPage::Maps || page_==NormalPage::Detail ||
           page_==NormalPage::Saves || page_==NormalPage::Entry || page_==NormalPage::SeedEntry;
  }
  bool can_continue() const;
  int world() const { return game_?game_->world():world_; }
  int option() const { return option_; }
  int map_index() const { return map_index_; }
  bool deck_open() const { return deck_open_; }
  int deck_index() const { return deck_index_; }
  const auto& inventory() const { return inventory_; }
  const auto& snapshot() const { return snapshot_; }
  const auto& previous() const { return previous_; }
  void maps(int index=0);
  void select_map(int steps,int count);
  void choose_map(const CreativeMapEntry&);
  void toggle_deck();
  void move_deck(int steps);
  void finish_confirm(std::uint32_t seed);
  std::uint32_t seed_value() const;
  int entry_count() const { return can_continue() ? 4 : 3; }
  const auto& saves() const { return saves_; }
  int selected() const { return selected_; }
  const Camera& camera() const { return camera_; }
  bool viewing() const { return page_==NormalPage::Playing || page_==NormalPage::Review; }
  enum class Prompt { None, Delete, Menu };
  bool asking() const { return prompt_==Prompt::Menu; }
  int choice() const { return choice_; }
  Prompt prompt() const { return prompt_; }
  std::u32string_view message() const { return message_; }
  void select_save(int step);
  void confirm_save();
  void request_delete();

  int entry_selection() const { return entry_selection_; }
  int pause_selection() const { return pause_selection_; }
  int seed_digit_index() const { return seed_digit_index_; }
  std::string seed_text() const;
  const GameSession* game() const { return game_ ? &*game_ : nullptr; }
  GameSession* game() { return game_ ? &*game_ : nullptr; }

  void entry_move(int steps);
  void entry_confirm(std::uint32_t auto_seed);
  void seed_move_digit(int steps);
  void seed_change_digit(int steps);
  void seed_confirm();
  void pause_move(int steps);
  bool pause_confirm();
  bool tick_autosave(float seconds,const Camera& camera);
  bool autosaved() const { return saved_notice_>0; }
  void back(const Camera& camera={});
  bool place(const Camera& camera={});

 private:
  bool refresh();
  bool save(bool manual);
  float autosave_time_=-1.f;
  float saved_notice_=0;
  void load(int index);
  std::filesystem::path folder_,slot_;
  std::vector<SaveEntry> saves_;
  CountedTurns counted_;
  int selected_=0;
  Prompt prompt_=Prompt::None;
  std::u32string_view message_;
  Camera camera_;
  PlayerProfile profile_;
  std::filesystem::path profile_path_;
  bool profile_error_ = false;
  std::size_t notice_index_ = 0;
  float notice_time_ = 0;
  NormalPage page_ = NormalPage::Entry;
  std::optional<GameSession> game_;
  int entry_selection_ = 0;
  int pause_selection_ = 0;
  std::array<int, 8> seed_digits_{};
  int seed_digit_index_ = 0;
  int world_=0,option_=0,map_index_=0,deck_index_=0;
  bool deck_open_=false;
  DeckSnapshot snapshot_;
  std::vector<std::pair<int,int>> inventory_;
  ChallengeStats previous_;
  void start_game(std::uint32_t seed);
  void capture_view(const Camera&);
  void mark_saved();
  bool dirty_=false;
  Camera saved_camera_;
  HexCoord saved_cursor_;
  int saved_rotation_=0, choice_=0;
  bool saved_highlight_=false;
};
