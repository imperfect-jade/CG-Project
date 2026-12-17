#include "app/normal_flow.hpp"

#include <cassert>

int main() {
  NormalFlow flow;
  flow.enter();
  assert(flow.choosing_game());
  assert(flow.page() == NormalPage::Entry && flow.entry_count() == 3);
  flow.entry_confirm(12345678);
  assert(!flow.choosing_game());
  assert(flow.page() == NormalPage::Playing);
  assert(flow.game()->seed() == 12345678);
  assert(flow.place());
  assert(flow.game()->remaining() >= 19);
  flow.back();
  assert(flow.page() == NormalPage::Paused);
  assert(!flow.choosing_game());
  flow.pause_move(2);
  assert(!flow.pause_confirm() && flow.prompt()==NormalFlow::Prompt::Menu);
  flow.move_choice(1);
  assert(flow.resolve()==NormalFlow::Prompt::Menu);
  flow.enter();
  assert(flow.entry_count() == 4);
  flow.entry_confirm(99); // Continue does not replace the live session.
  assert(flow.page() == NormalPage::Playing && flow.game()->remaining() >= 19);

  flow.enter();
  flow.entry_move(2); // From Continue to Seed Entry.
  flow.entry_confirm(99);
  assert(flow.page() == NormalPage::SeedEntry);
  assert(flow.choosing_game());
  assert(flow.seed_text() == "00000000");
  flow.seed_change_digit(-1);
  assert(flow.seed_text() == "90000000");
  flow.seed_change_digit(1);
  flow.seed_move_digit(1);
  flow.seed_change_digit(1);
  assert(flow.seed_text() == "01000000");
  flow.seed_confirm();
  assert(flow.prompt() == NormalFlow::Prompt::New);
  assert(flow.choosing_game());
  assert(flow.game()->seed() == 12345678);
  flow.back();
  assert(flow.page() == NormalPage::SeedEntry);
  flow.seed_confirm();
  flow.move_choice(1);
  flow.resolve();
  assert(flow.page() == NormalPage::Playing);
  assert(flow.game()->seed() == 1000000);
  assert(flow.game()->remaining() == 20);

  flow.enter();
  flow.entry_move(2);
  flow.entry_confirm(0);
  assert(flow.page() == NormalPage::SeedEntry);
  flow.seed_confirm();
  assert(flow.prompt() == NormalFlow::Prompt::New);
  flow.move_choice(1);
  flow.resolve();
  assert(flow.game()->seed() == 0);

  flow.enter();
  flow.entry_move(1);
  flow.entry_confirm(42);
  assert(flow.prompt() == NormalFlow::Prompt::New && flow.game()->seed() == 0);
  flow.move_choice(1);
  flow.resolve();
  assert(flow.game()->seed() == 42 && flow.game()->remaining() == 20);

  // In rule v5 this seed earns more tiles on the final placement in a straight line.
  NormalFlow rewarded;
  rewarded.enter();
  rewarded.entry_confirm(4261);
  do {
    assert(rewarded.place());
  } while (rewarded.game()->remaining() > 1);
  assert(rewarded.game()->remaining() == 1 && rewarded.place());
  const auto& award = rewarded.game()->last_award();
  assert(award.bonus_tiles + award.milestone_tiles > 0);
  assert(rewarded.page() == NormalPage::Playing && rewarded.place());
}
