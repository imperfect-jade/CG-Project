#pragma once

#include "game/session.hpp"

#include <array>
#include <filesystem>
#include <cstdint>
#include <optional>
#include <string>

enum class NormalPage { Entry, SeedEntry, ConfirmNew, Playing, Paused, Finished };

class NormalFlow {
 public:
  void open_profile(const std::filesystem::path& path);
  const PlayerProfile& profile() const { return profile_; }
  bool profile_error() const { return profile_error_; }
  void advance_notice(float seconds);
  const LandmarkDefinition* notice() const;
  void enter();
  NormalPage page() const { return page_; }
  bool choosing_game() const {
    return page_==NormalPage::Entry || page_==NormalPage::SeedEntry || page_==NormalPage::ConfirmNew;
  }
  int entry_count() const { return game_ ? 3 : 2; }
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
  void confirm_new();
  void pause_move(int steps);
  bool pause_confirm();
  void back();
  bool place();

 private:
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
  bool pending_from_seed_ = false;
};
