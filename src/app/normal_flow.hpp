#pragma once

#include "io/normal_save.hpp"
#include "io/player_profile.hpp"

#include <array>
#include <filesystem>
#include <cstdint>
#include <optional>
#include <string>

enum class NormalPage { Entry, SeedEntry, Playing, Paused, Finished, Saves, Review };

class NormalFlow {
 public:
  void open_saves(const std::filesystem::path& folder);
  void open_profile(const std::filesystem::path& path);
  const PlayerProfile& profile() const { return profile_; }
  bool profile_error() const { return profile_error_; }
  void advance_notice(float seconds);
  const LandmarkDefinition* notice() const;
  void enter();
  NormalPage page() const { return page_; }
  bool choosing_game() const {
    return page_==NormalPage::Saves || page_==NormalPage::Entry || page_==NormalPage::SeedEntry;
  }
  bool can_continue() const;
  int entry_count() const { return can_continue() ? 4 : 3; }
  const auto& saves() const { return saves_; }
  int selected() const { return selected_; }
  const Camera& camera() const { return review_ ? review_camera_ : camera_; }
  bool viewing() const { return page_==NormalPage::Playing || page_==NormalPage::Review; }
  enum class Prompt { None, Delete, Load, New, Menu, Quit };
  bool asking() const { return prompt_!=Prompt::None && prompt_!=Prompt::Delete; }
  bool request_quit(const Camera& camera);
  int choice() const { return choice_; }
  void move_choice(int step) { choice_=(choice_+step+3)%3; }
  void cancel() { prompt_=Prompt::None; message_={}; }
  Prompt resolve();
  Prompt prompt() const { return prompt_; }
  std::u32string_view message() const { return message_; }
  void select_save(int step);
  void confirm_save();
  void request_delete();

  int entry_selection() const { return entry_selection_; }
  int pause_selection() const { return pause_selection_; }
  int seed_digit_index() const { return seed_digit_index_; }
  std::string seed_text() const;
  const GameSession* game() const { return review_ ? &*review_ : game_ ? &*game_ : nullptr; }
  GameSession* game() { return review_ ? &*review_ : game_ ? &*game_ : nullptr; }

  void entry_move(int steps);
  void entry_confirm(std::uint32_t auto_seed);
  void seed_move_digit(int steps);
  void seed_change_digit(int steps);
  void seed_confirm();
  void pause_move(int steps);
  bool pause_confirm();
  void back(const Camera& camera={});
  bool place(const Camera& camera={});

 private:
  void refresh();
  bool save();
  void load(int index);
  std::filesystem::path folder_,slot_;
  std::vector<SaveEntry> saves_;
  CountedTurns counted_;
  int selected_=0;
  Prompt prompt_=Prompt::None;
  std::u32string_view message_;
  Camera camera_,review_camera_;
  std::optional<GameSession> review_;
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
  std::uint32_t pending_seed_ = 0;
  void confirm_new();
  bool ask(Prompt);
  void capture_view(const Camera&);
  void mark_saved();
  bool dirty_=false;
  Camera saved_camera_;
  HexCoord saved_cursor_;
  int saved_rotation_=0, choice_=0;
  bool saved_highlight_=false;
};
