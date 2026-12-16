#include "app_state.hpp"
#include "game/landmarks.hpp"

void AppState::move_collection(int horizontal, int vertical) {
  const int count = static_cast<int>(landmarks.size());
  if (horizontal) collection_selection ^= 1;
  else collection_selection = (collection_selection - 2 * vertical + count) % count;
}

void AppState::move_creative_cursor(int direction) {
  if (!editor.can_move_cursor()) return;
  const auto step = hex_neighbors[direction];
  editor.cursor.q += step.q;
  editor.cursor.r += step.r;
}

void AppState::apply(Action action, const PlayerProfile& profile) {
  if (screen == Screen::Quit) return;
  if (screen == Screen::Editor) {
    if ((action==Action::Back && editor.back()) ||
        (action==Action::Confirm && editor.panel==BuildPanel::Leave)) {
      editor.start(profile);
      screen=creative_selection ? Screen::Worlds : Screen::Creative;
    } else if (action==Action::Confirm) editor.confirm();
    return;
  }
  if (screen == Screen::Creative || screen == Screen::Worlds) {
    if (action == Action::Back) {
      screen = screen == Screen::Worlds ? Screen::Creative : Screen::Menu;
    } else if (action == Action::Confirm) {
      if (screen == Screen::Creative && creative_selection == 1) screen = Screen::Worlds;
      else {
        editor.start(profile);
        screen = Screen::Editor;
      }
    } else if (screen == Screen::Creative) creative_selection ^= 1;
    return;
  }
  if (screen == Screen::Settings) {
    if (action == Action::Left) settings_selection = (settings_selection + 2) % 3;
    if (action == Action::Right) settings_selection = (settings_selection + 1) % 3;
    if (action == Action::Back) screen = Screen::Menu;
    if (action == Action::Confirm)
      screen = settings_selection == 0 ? Screen::Music : settings_selection == 1 ? Screen::Materials : Screen::Controls;
    return;
  }
  if (screen == Screen::Music || screen == Screen::Controls || screen == Screen::Materials) {
    if (action == Action::Back) screen = Screen::Settings;
    return;
  }
  if (screen != Screen::Menu) {
    if (action == Action::Back) screen = Screen::Menu;
    return;
  }
  if (action == Action::Left) selection = (selection + 4) % 5;
  if (action == Action::Right) selection = (selection + 1) % 5;
  if (action == Action::Back) screen = Screen::Quit;
  if (action == Action::Confirm) {
    creative_selection = 0;
    screen = selection == 0 ? Screen::Normal
           : selection == 1 ? Screen::Creative : selection == 2 ? Screen::Settings
           : selection == 3 ? Screen::Collection : Screen::Quit;
  }
}
