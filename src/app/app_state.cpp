#include "app_state.hpp"

void AppState::apply(Action action) {
  if (screen == Screen::Quit) return;
  if (screen != Screen::Menu) {
    if (action == Action::Back) screen = Screen::Menu;
    return;
  }
  if (action == Action::Left) selection = (selection + 3) % 4;
  if (action == Action::Right) selection = (selection + 1) % 4;
  if (action == Action::Back) screen = Screen::Quit;
  if (action == Action::Confirm) {
    screen = selection == 0 ? Screen::Normal
           : selection == 1 ? Screen::Creative : selection == 2 ? Screen::Materials : Screen::Quit;
  }
}
