#pragma once

enum class Screen { Menu, Normal, Creative, Settings, Music, Controls, Materials, Quit };
enum class Action { Left, Right, Confirm, Back };

struct AppState {
  Screen screen = Screen::Menu;
  int selection = 0;
  int settings_selection = 0; // Music, materials, controls
  int music_row = 0; // Playback, loop mode, then tracks.
  void apply(Action action);
};
