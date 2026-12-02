#include "normal_flow.hpp"

void NormalFlow::enter() {
  page_ = NormalPage::Entry;
  entry_selection_ = 0;
}

void NormalFlow::entry_move(int steps) {
  const int count = entry_count();
  entry_selection_ = (entry_selection_ + steps + count) % count;
}

void NormalFlow::entry_confirm(std::uint32_t auto_seed) {
  const int choice = entry_selection_ - (game_ ? 1 : 0);
  if (choice < 0) {
    page_ = NormalPage::Playing;
  } else if (choice == 0) {
    pending_seed_ = auto_seed;
    pending_from_seed_ = false;
    if (game_) page_ = NormalPage::ConfirmNew;
    else confirm_new();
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
  pending_seed_ = 0;
  for (int digit : seed_digits_) pending_seed_ = pending_seed_ * 10 + static_cast<std::uint32_t>(digit);
  pending_from_seed_ = true;
  if (game_) page_ = NormalPage::ConfirmNew;
  else confirm_new();
}

void NormalFlow::confirm_new() {
  game_.emplace();
  game_->new_game(pending_seed_);
  page_ = NormalPage::Playing;
}

void NormalFlow::pause_move(int steps) {
  pause_selection_ = (pause_selection_ + steps + 2) % 2;
}

bool NormalFlow::pause_confirm() {
  if (pause_selection_ == 0) {
    page_ = NormalPage::Playing;
    return false;
  }
  enter();
  return true;
}

void NormalFlow::back() {
  if (page_ == NormalPage::ConfirmNew) page_ = pending_from_seed_ ? NormalPage::SeedEntry : NormalPage::Entry;
  else if (page_ == NormalPage::SeedEntry || page_ == NormalPage::Finished) enter();
  else if (page_ == NormalPage::Playing) {
    page_ = NormalPage::Paused;
    pause_selection_ = 0;
  } else if (page_ == NormalPage::Paused) page_ = NormalPage::Playing;
}

bool NormalFlow::place() {
  if (page_ != NormalPage::Playing || !game_->place()) return false;
  if (!game_->current()) page_ = NormalPage::Finished;
  return true;
}
